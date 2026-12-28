#include "AuthorReviewModel.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "fnd/ScopedCall.h"
#include "fnd/algorithm.h"

#include "database/interface/IDatabase.h"
#include "database/interface/IQuery.h"

#include "interface/constants/SettingsConstant.h"
#include "interface/localization.h"
#include "interface/logic/AuthorReviewModelRole.h"

#include "Constant.h"
#include "log.h"
#include "zip.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

using Role = AuthorReviewModelRole;

class Model final : public QAbstractListModel
{
	struct Item
	{
		long long id;
		QString   time;
		QString   name;
		QString   title;
		QString   text;
	};

	using Items = std::vector<Item>;

public:
	static std::unique_ptr<QAbstractItemModel>
	Create(const ISettings& settings, const ICollectionProvider& collectionProvider, std::shared_ptr<const IDatabaseProvider> databaseProvider, std::shared_ptr<const IZipFactory> zipFactory)
	{
		return std::make_unique<Model>(
			settings.Get(Constant::Settings::SHOW_REMOVED_BOOKS_KEY, false),
			collectionProvider.ActiveCollectionExists() ? collectionProvider.GetActiveCollection().GetAdditionalFolder() : QString {},
			std::move(databaseProvider),
			std::move(zipFactory)
		);
	}

	Model(const bool showRemoved, const QString& folder, std::shared_ptr<const IDatabaseProvider> databaseProvider, std::shared_ptr<const IZipFactory> zipFactory)
		: m_showRemoved { showRemoved }
		, m_folder { folder + "/" + Inpx::REVIEWS_FOLDER }
		, m_databaseProvider { std::move(databaseProvider) }
		, m_zipFactory { std::move(zipFactory) }
	{
	}

private: // QAbstractItemModel
	int rowCount(const QModelIndex& parent) const override
	{
		return parent.isValid() ? 0 : static_cast<int>(std::size(m_items));
	}

	QVariant data(const QModelIndex& index, const int role) const override
	{
		assert(index.isValid() && index.row() < rowCount({}));
		const auto& item = m_items[index.row()];

		switch (role)
		{
			case Qt::DisplayRole:
				return QString("%1, %2. \"%3\"\n%4").arg(item.time, item.name, item.title, item.text);

			case Role::BookId:
				return item.id;

			default:
				break;
		}
		return {};
	}

	bool setData(const QModelIndex& index, const QVariant& value, const int role) override
	{
		if (role != Role::AuthorId)
			return QAbstractListModel::setData(index, value, role);

		Reset(value.toLongLong());
		return true;
	}

private:
	void Reset(const long long authorId)
	{
		m_databaseProvider->Execute({ "Get author reviews", [this, authorId](DB::IDatabase& db) {
										 return [this, items = GetReviews(authorId, db)](size_t) mutable {
											 const ScopedCall resetGuard(
												 [this] {
													 beginResetModel();
												 },
												 [this] {
													 endResetModel();
												 }
											 );
											 m_items = std::move(items);
										 };
									 } });
	}

	Items GetReviews(const long long authorId, DB::IDatabase& db) const
	{
		constexpr auto queryText = R"(
select r.Folder, b.BookID, f.FolderTitle||'#'||b.FileName, b.Title 
	from Reviews r 
	join Books_View b on b.BookID = r.BookID and b.IsDeleted != ? 
	join Folders f on f.FolderID = b.FolderID
	join Author_List a on a.BookID = r.BookID and a.AuthorID = ? 
	order by r.Folder
)";

		Items items;

		std::shared_ptr<const IZip> zip;
		QString                     folder;
		const auto                  getZip = [&](const DB::IQuery& query) {
			if (!Util::Set(folder, QString(query.Get<const char*>(0))))
				return assert(zip);

			zip.reset();
			zip = m_zipFactory->ReadFile(m_folder.filePath(folder));
		};

		for (const auto query = db.CreateQuery(queryText, m_showRemoved ? 2 : 1, authorId); const auto& rec : *query)
			if (getZip(rec), zip)
				GetReviews(items, rec, *zip);

		return items;
	}

	void GetReviews(Items& items, const DB::IQuery& query, const IZip& zip) const
	{
		const auto    bookId = query.Get<long long>(1);
		const QString uid    = query.Get<const char*>(2);
		QString       title  = query.Get<const char*>(3);

		const auto stream = zip.Read(uid);
		if (!stream)
		{
			PLOGE << "Cannot extract " << uid;
			return;
		}

		QJsonParseError parseError;
		const auto      doc = QJsonDocument::fromJson(stream->GetStream().readAll(), &parseError);
		if (parseError.error != QJsonParseError::NoError)
		{
			PLOGE << parseError.errorString();
			return;
		}

		auto toItem = [bookId, title = std::move(title)](auto&& reviewValue) {
			assert(reviewValue.isObject());
			const auto reviewObject = reviewValue.toObject();
			auto       name         = reviewObject[Inpx::NAME].toString();
			return Item { bookId,
			              reviewObject[Inpx::TIME].toString(),
			              name.isEmpty() ? Loc::Tr(Loc::Ctx::COMMON, Loc::ANONYMOUS) : std::move(name),
			              title,
			              reviewObject[Inpx::TEXT].toString().replace("<br/>", "\n").append('\n') };
		};

		assert(doc.isArray());
		std::ranges::transform(doc.array(), std::back_inserter(items), std::move(toItem));
	}

private:
	const bool                                     m_showRemoved;
	const QDir                                     m_folder;
	const std::shared_ptr<const IDatabaseProvider> m_databaseProvider;
	const std::shared_ptr<const IZipFactory>       m_zipFactory;
	Items                                          m_items;
};

} // namespace

AuthorReviewModel::AuthorReviewModel(
	const std::shared_ptr<const ISettings>&           settings,
	const std::shared_ptr<const ICollectionProvider>& collectionProvider,
	std::shared_ptr<const IDatabaseProvider>          databaseProvider,
	std::shared_ptr<const IZipFactory>                zipFactory,
	QObject*                                          parent
)
	: QSortFilterProxyModel(parent)
	, m_source { Model::Create(*settings, *collectionProvider, std::move(databaseProvider), std::move(zipFactory)) }
{
	QSortFilterProxyModel::setSourceModel(m_source.get());

	PLOGV << "AuthorReviewModel created";
}

AuthorReviewModel::~AuthorReviewModel()
{
	PLOGV << "AuthorReviewModel destroyed";
}
