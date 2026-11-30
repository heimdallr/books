#include "DataProvider.h"

#include <QTimer>

#include "fnd/FindPair.h"
#include "fnd/UiTimer.h"
#include "fnd/algorithm.h"
#include "fnd/observable.h"

#include "database/interface/IDatabase.h"
#include "database/interface/IQuery.h"

#include "interface/constants/Enums.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/logic/IDataProvider.h"

#include "database/DatabaseUtil.h"

#include "BooksTreeGenerator.h"
#include "DataItem.h"
#include "log.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

struct BooksViewModeDescription
{
	IBooksRootGenerator::Generator  generator;
	QueryDescription::MappingGetter mapping;
};

constexpr std::pair<ViewMode, BooksViewModeDescription> BOOKS_GENERATORS[] {
	{ ViewMode::List, { &IBooksRootGenerator::GetList, &QueryDescription::GetListMapping } },
	{ ViewMode::Tree, { &IBooksRootGenerator::GetTree, &QueryDescription::GetTreeMapping } },
};

template <typename F>
void EnumerateBooks(IDataItem& parent, const F& functor)
{
	for (size_t i = 0, sz = parent.GetChildCount(); i < sz; ++i)
		if (const auto child = parent.GetChild(i); child->To<BookItem>())
			functor(*child);
		else
			EnumerateBooks(*child, functor);
}

} // namespace

class DataProvider::Impl final
    : public Observable<IBookInfoProvider::IObserver>
    , public std::enable_shared_from_this<Impl>
{
public:
	Impl(
		std::shared_ptr<const ISettings>             settings,
		std::shared_ptr<const ICollectionProvider>   collectionProvider,
		std::shared_ptr<const IDatabaseProvider>     databaseProvider,
		std::shared_ptr<const IFilterProvider>       filterProvider,
		std::shared_ptr<INavigationQueryExecutor>    navigationQueryExecutor,
		std::shared_ptr<IAuthorAnnotationController> authorAnnotationController
	)
		: m_settings { std::move(settings) }
		, m_collectionProvider { std::move(collectionProvider) }
		, m_databaseProvider { std::move(databaseProvider) }
		, m_filterProvider { std::move(filterProvider) }
		, m_navigationQueryExecutor { std::move(navigationQueryExecutor) }
		, m_authorAnnotationController { std::move(authorAnnotationController) }
	{
		if (m_collectionProvider->ActiveCollectionExists())
			DatabaseUtil::CreateHistoryTable(*m_databaseProvider->GetDatabaseWritable(), *m_settings);
	}

	void SetNavigationMode(const NavigationMode navigationMode)
	{
		Util::Set(m_navigationMode, navigationMode, [this] {
			m_navigationId.clear();
			Perform(&IObserver::OnNavigationModeChanged);
		});
	}

	void SetNavigationId(QString id, const bool force)
	{
		if (force)
			m_booksGenerator.reset();

		m_navigationId = std::move(id);
		if (m_booksViewMode != ViewMode::Unknown)
			m_booksTimer->start();
	}

	void SetBooksViewMode(const ViewMode viewMode)
	{
		m_booksViewMode = viewMode;
		if (!m_navigationId.isEmpty())
			m_booksTimer->start();
	}

	void SetNavigationRequestCallback(Callback callback)
	{
		m_navigationRequestCallback = std::move(callback);
	}

	void SetBookRequestCallback(Callback callback)
	{
		m_booksRequestCallback = std::move(callback);
	}

	void RequestNavigation(const bool force) const
	{
		m_requestNavigationForce = force;
		m_navigationTimer->start();
	}

	void RequestBooks(const bool force) const
	{
		if (force)
			m_booksGenerator.reset();

		m_booksTimer->start();
	}

	NavigationMode GetNavigationMode() const noexcept
	{
		return m_navigationMode;
	}

	const QString& GetNavigationID() const noexcept
	{
		return m_navigationId;
	}

	BookInfo GetBookInfo(const long long id) const
	{
		assert(m_booksGenerator);
		return m_booksGenerator->GetBookInfo(id);
	}

	void RequestRoot()
	{
		if (m_booksGenerator)
			Perform(&IBookInfoProvider::IObserver::OnBooksSelected, m_navigationMode, static_cast<IBooksRootGenerator&>(*m_booksGenerator).GetRoot());
	}

private:
	void RequestNavigationImpl()
	{
		m_navigationQueryExecutor->RequestNavigation(
			m_navigationMode,
			[this, alive = weak_from_this()](const NavigationMode mode, IDataItem::Ptr root) {
				if (!alive.expired())
					SendNavigationCallback(mode, std::move(root));
			},
			m_requestNavigationForce
		);
	}

	void RequestBooksImpl()
	{
		if (m_booksViewMode == ViewMode::Unknown)
			return SendBooksCallback(m_navigationId, {}, {});

		const auto booksGeneratorReady = m_booksGenerator && m_booksGenerator->GetNavigationMode() == m_navigationMode && m_booksGenerator->GetNavigationId() == m_navigationId;

		const auto& description                    = m_navigationQueryExecutor->GetQueryDescription(m_navigationMode);
		const auto& [booksGenerator, columnMapper] = FindSecond(BOOKS_GENERATORS, m_booksViewMode);

		if (booksGeneratorReady && m_booksGenerator->GetBooksViewMode() == m_booksViewMode)
			return SendBooksCallback(m_navigationId, m_booksGenerator->GetCached(), (description.*columnMapper)());

		if (m_lastNavigationMode == m_navigationMode && m_lastNavigationId == m_navigationId && m_settings->Get(Constant::Settings::PREFER_KEEP_CHECK, false))
		{
			m_checkedCache.clear();
			if (m_rootCache)
				EnumerateBooks(*m_rootCache, [this](const IDataItem& item) {
					if (item.GetCheckState() == Qt::Checked)
						m_checkedCache.insert(item.GetId());
				});
		}

		m_databaseProvider->Execute(
			{ "Get books",
			  [this,
			   alive          = weak_from_this(),
			   navigationMode = m_navigationMode,
			   navigationId   = m_navigationId,
			   viewMode       = m_booksViewMode,
			   generator      = std::move(m_booksGenerator),
			   booksGeneratorReady,
			   &description,
			   &booksGenerator,
			   &columnMapper](DB::IDatabase& db) mutable {
				  QString authorName;
				  if (!booksGeneratorReady)
				  {
					  const auto& activeCollection = m_collectionProvider->GetActiveCollection();
					  generator                    = std::make_unique<BooksTreeGenerator>(*m_settings, activeCollection, db, *m_databaseProvider, navigationMode, navigationId, description, *m_filterProvider);

					  if (navigationMode == NavigationMode::Authors && !navigationId.isEmpty())
					  {
						  const auto query = db.CreateQuery(QString("select " FLIBRARY_SQL_FULL_AUTHOR_NAME " from Authors a where a.AuthorID = %1").arg(navigationId).toStdString());
						  query->Execute();
						  assert(!query->Eof());
						  authorName = query->Get<const char*>(0);
					  }
				  }

				  generator->SetBooksViewMode(viewMode);
				  auto root = std::invoke(booksGenerator, *generator, std::cref(description));
				  return [this,
				          alive = std::move(alive),
				          navigationMode,
				          navigationId = std::move(navigationId),
				          root         = std::move(root),
				          generator    = std::move(generator),
				          authorName   = std::move(authorName),
				          &description,
				          &columnMapper](size_t) mutable {
					  if (alive.expired())
						  return;

					  m_booksGenerator     = std::move(generator);
					  m_rootCache          = root;
					  m_lastNavigationMode = navigationMode;
					  m_lastNavigationId   = navigationId;

					  if (!m_checkedCache.empty())
					  {
						  assert(m_rootCache);
						  EnumerateBooks(*m_rootCache, [this](IDataItem& item) {
							  if (m_checkedCache.contains(item.GetId()))
								  item.SetCheckState(Qt::Checked);
						  });
						  m_checkedCache.clear();
					  }

					  SendBooksCallback(navigationId, std::move(root), (description.*columnMapper)());
					  Perform(&IBookInfoProvider::IObserver::OnBooksSelected, navigationMode, static_cast<IBooksRootGenerator&>(*m_booksGenerator).GetRoot());
					  if (!authorName.isEmpty())
						  m_authorAnnotationController->SetAuthor(navigationId.toLongLong(), std::move(authorName));
				  };
			  } },
			2
		);
	}

	void SendNavigationCallback(const NavigationMode mode, IDataItem::Ptr root) const
	{
		if (mode == m_navigationMode)
			m_navigationRequestCallback(std::move(root));
	}

	void SendBooksCallback(const QString& id, IDataItem::Ptr root, const BookItem::Mapping& columnMapping) const
	{
		if (id != m_navigationId)
			return m_booksRequestCallback({});

		BookItem::mapping = &columnMapping;
		m_booksRequestCallback(std::move(root));
	}

private:
	NavigationMode m_navigationMode { NavigationMode::Unknown }, m_lastNavigationMode { NavigationMode::Unknown };
	ViewMode       m_booksViewMode { ViewMode::Unknown };
	QString        m_navigationId, m_lastNavigationId;
	Callback       m_navigationRequestCallback;
	Callback       m_booksRequestCallback;

	// The results of the database work above reach the main thread in queued calls, which can come after this object is
	// destroyed, when the app restarts or closes while a list loads: they check this token first
	std::shared_ptr<char> m_alive { std::make_shared<char>() };

	std::unordered_set<QString> m_checkedCache;

	mutable bool                                m_requestNavigationForce { false };
	mutable std::shared_ptr<BooksTreeGenerator> m_booksGenerator;

	std::shared_ptr<const ISettings>                                m_settings;
	std::shared_ptr<const ICollectionProvider>                      m_collectionProvider;
	std::shared_ptr<const IDatabaseProvider>                        m_databaseProvider;
	std::shared_ptr<const IFilterProvider>                          m_filterProvider;
	PropagateConstPtr<INavigationQueryExecutor, std::shared_ptr>    m_navigationQueryExecutor;
	PropagateConstPtr<IAuthorAnnotationController, std::shared_ptr> m_authorAnnotationController;
	std::unique_ptr<QTimer>                                         m_navigationTimer { Util::CreateUiTimer([&] {
		RequestNavigationImpl();
	}) };
	std::unique_ptr<QTimer> m_booksTimer { Util::CreateUiTimer([&] {
		RequestBooksImpl();
	}) };

	IDataItem::Ptr m_rootCache;
};

DataProvider::DataProvider(
	std::shared_ptr<const ISettings>             settings,
	std::shared_ptr<const ICollectionProvider>   collectionProvider,
	std::shared_ptr<const IDatabaseProvider>     databaseProvider,
	std::shared_ptr<const IFilterProvider>       filterProvider,
	std::shared_ptr<INavigationQueryExecutor>    navigationQueryExecutor,
	std::shared_ptr<IAuthorAnnotationController> authorAnnotationController
)
	: m_impl(std::move(settings), std::move(collectionProvider), std::move(databaseProvider), std::move(filterProvider), std::move(navigationQueryExecutor), std::move(authorAnnotationController))
{
	PLOGV << "DataProvider created";
}

DataProvider::~DataProvider()
{
	PLOGV << "DataProvider destroyed";
}

void DataProvider::SetNavigationMode(const NavigationMode navigationMode)
{
	m_impl->SetNavigationMode(navigationMode);
}

void DataProvider::SetNavigationId(QString id, const bool force)
{
	m_impl->SetNavigationId(std::move(id), force);
}

void DataProvider::SetBooksViewMode(const ViewMode viewMode)
{
	m_impl->SetBooksViewMode(viewMode);
}

void DataProvider::SetNavigationRequestCallback(Callback callback)
{
	m_impl->SetNavigationRequestCallback(std::move(callback));
}

void DataProvider::SetBookRequestCallback(Callback callback)
{
	m_impl->SetBookRequestCallback(std::move(callback));
}

void DataProvider::RequestNavigation(const bool force) const
{
	m_impl->RequestNavigation(force);
}

void DataProvider::RequestBooks(const bool force) const
{
	m_impl->RequestBooks(force);
}

NavigationMode DataProvider::GetNavigationMode() const noexcept
{
	return m_impl->GetNavigationMode();
}

const QString& DataProvider::GetNavigationID() const noexcept
{
	return m_impl->GetNavigationID();
}

BookInfo DataProvider::GetBookInfo(const long long id) const
{
	return m_impl->GetBookInfo(id);
}

void DataProvider::RequestRoot()
{
	m_impl->RequestRoot();
}

void DataProvider::RegisterObserver(IObserver* observer)
{
	m_impl->Register(observer);
}

void DataProvider::UnregisterObserver(IObserver* observer)
{
	m_impl->Unregister(observer);
}
