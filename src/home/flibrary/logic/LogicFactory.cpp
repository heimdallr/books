#include "LogicFactory.h"

#include <QProcess>
#include <QTemporaryDir>
#include <QCoreApplication>

#include "fnd/FindPair.h"
#include "fnd/Settings.h"

#include "interface/constants/Enums.h"
#include "interface/constants/Localization.h"
#include "interface/constants/ModelRole.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/logic/IBookSearchController.h"
#include "interface/logic/IBooksContextMenuProvider.h"
#include "interface/logic/IBooksExtractor.h"
#include "interface/logic/ICollectionCleaner.h"
#include "interface/logic/IGroupController.h"
#include "interface/logic/IOpdsController.h"
#include "interface/logic/IScriptController.h"
#include "interface/logic/IUpdateChecker.h"
#include "interface/logic/IUserDataController.h"

#include "Annotation/ArchiveParser.h"
#include "Hypodermic/Hypodermic.h"
#include "TreeViewController/TreeViewControllerBooks.h"
#include "TreeViewController/TreeViewControllerNavigation.h"
#include "extract/InpxGenerator.h"
#include "genre/Genre.h"
#include "network/rest/connection/ConnectionFactory.h"
#include "shared/ZipProgressCallback.h"
#include "util/bookhash/flihash.h"
#include "util/translit.h"

#include "log.h"

#include "config/version.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

class ReaderProcess final : QProcess
{
public:
	ReaderProcess(const QString& process, const QString& fileName, std::shared_ptr<ILogicFactory::ITemporaryDir> temporaryDir, QObject* parent = nullptr)
		: QProcess(parent)
		, m_temporaryDir(std::move(temporaryDir))
	{
		start(process, { fileName });
		m_isStarted = waitForStarted();
		connect(this, qOverload<int, ExitStatus>(&QProcess::finished), this, &QObject::deleteLater);
	}

	bool IsStarted() const noexcept
	{
		return m_isStarted;
	}

private:
	std::shared_ptr<ILogicFactory::ITemporaryDir> m_temporaryDir;
	bool                                          m_isStarted { false };
};

class QTemporaryDirWrapper final : public ILogicFactory::ITemporaryDir
{
private: // ILogicFactory::ITemporaryDir
	QString filePath(const QString& fileName) const override
	{
		return m_impl.filePath(fileName);
	}

	QString path() const override
	{
		return m_impl.path();
	}

private:
	QTemporaryDir m_impl;
};

class QDirWrapper final : public ILogicFactory::ITemporaryDir
{
public:
	explicit QDirWrapper(const QString& path)
		: m_impl { path }
	{
		if (!m_impl.exists())
			m_impl.mkpath(".");
	}

private: // ILogicFactory::ITemporaryDir
	QString filePath(const QString& fileName) const override
	{
		return m_impl.filePath(fileName);
	}

	QString path() const override
	{
		return m_impl.path();
	}

private:
	QDir m_impl;
};

class SingleTemporaryDir : public ILogicFactory::ITemporaryDir
{
	NON_COPY_MOVABLE(SingleTemporaryDir)

public:
	SingleTemporaryDir() = default;

	~SingleTemporaryDir() override
	{
		m_impl.removeRecursively();
	}

private: // ILogicFactory::ITemporaryDir
	QString filePath(const QString& fileName) const override
	{
		if (!m_impl.exists() && !m_impl.mkpath("."))
		{
			PLOGE << "Cannot create " << m_impl.path();
		}

		return m_impl.filePath(fileName);
	}

	QString path() const override
	{
		return m_impl.path();
	}

private:
	QDir m_impl { QDir::tempPath() + "/" + PRODUCT_ID };
};

constexpr auto EXPORT_TRANSLITERATE_MODE_KEY = "Preferences/Export/TransliterationMode";
#define TRANSLITERATE_MODE_ITEMS_X_MACRO        \
	TRANSLITERATE_MODE_ITEM(None)               \
	TRANSLITERATE_MODE_ITEM(FileNameOnly)       \
	TRANSLITERATE_MODE_ITEM(AllExceptUserPath)  \
	TRANSLITERATE_MODE_ITEM(All)

class FilledTemplateConverterNone final : public IFillTemplateConverter
{
public:
	static std::shared_ptr<IFillTemplateConverter> Create()
	{
		return std::make_shared<FilledTemplateConverterNone>();
	}

private: // IFilledTemplateConverter
	bool IsValid() const noexcept override
	{
		return true;
	}

	void Fill(DB::IDatabase& db, const QString& outputFileTemplate, Util::ExtractedBook& book, const QString& dstFolder) const override
	{
		book.dstFileName = outputFileTemplate;
		IScriptController::SetMacro(book.dstFileName, IScriptController::Macro::UserDestinationFolder, dstFolder);
		ILogicFactory::FillScriptTemplate(db, book.dstFileName, book);
	}
};

class FilledTemplateTransliterator : public IFillTemplateConverter
{
protected:
	FilledTemplateTransliterator() = default;

private: // IFilledTemplateConverter
	bool IsValid() const noexcept override
	{
		return m_transliterator.IsReady();
	}

protected:
	Util::Transliterator m_transliterator;
};

class FilledTemplateConverterFileNameOnly final : public FilledTemplateTransliterator
{
public:
	static std::shared_ptr<IFillTemplateConverter> Create()
	{
		return std::make_shared<FilledTemplateConverterFileNameOnly>();
	}

private: // IFilledTemplateConverter
	void Fill(DB::IDatabase& db, const QString& outputFileTemplate, Util::ExtractedBook& book, const QString& dstFolder) const override
	{
		book.dstFileName = outputFileTemplate;
		IScriptController::SetMacro(book.dstFileName, IScriptController::Macro::UserDestinationFolder, dstFolder);
		ILogicFactory::FillScriptTemplate(db, book.dstFileName, book);

		const QFileInfo fileInfo(book.dstFileName);
		auto            fileName = fileInfo.fileName();
		fileName                 = m_transliterator.Transliterate(fileName);
		book.dstFileName         = fileInfo.dir().filePath(fileName);
	}
};

class FilledTemplateConverterAllExceptUserPath final : public FilledTemplateTransliterator
{
public:
	static std::shared_ptr<IFillTemplateConverter> Create()
	{
		return std::make_shared<FilledTemplateConverterAllExceptUserPath>();
	}

private: // IFilledTemplateConverter
	void Fill(DB::IDatabase& db, const QString& outputFileTemplate, Util::ExtractedBook& book, const QString& dstFolder) const override
	{
		static constexpr auto* userDestinationFolder = IScriptController::s_commandMacros[static_cast<size_t>(IScriptController::Macro::UserDestinationFolder)].second;
		book.dstFileName                             = outputFileTemplate;
		book.dstFileName.replace(userDestinationFolder, "|UserDestinationFolder|");
		ILogicFactory::FillScriptTemplate(db, book.dstFileName, book);
		book.dstFileName.replace("|UserDestinationFolder|", userDestinationFolder);
		book.dstFileName = m_transliterator.Transliterate(outputFileTemplate);
		IScriptController::SetMacro(book.dstFileName, IScriptController::Macro::UserDestinationFolder, dstFolder);
	}
};

class FilledTemplateConverterAll final : public FilledTemplateTransliterator
{
public:
	static std::shared_ptr<IFillTemplateConverter> Create()
	{
		return std::make_shared<FilledTemplateConverterAll>();
	}

private: // IFilledTemplateConverter
	void Fill(DB::IDatabase& db, const QString& outputFileTemplate, Util::ExtractedBook& book, const QString& dstFolder) const override
	{
		book.dstFileName = outputFileTemplate;
		IScriptController::SetMacro(book.dstFileName, IScriptController::Macro::UserDestinationFolder, dstFolder);
		ILogicFactory::FillScriptTemplate(db, book.dstFileName, book);
		book.dstFileName = m_transliterator.Transliterate(outputFileTemplate);
	}
};

constexpr std::pair<const char*, std::shared_ptr<IFillTemplateConverter> (*)()> TRANSLITERATE_MODES[] {
#define TRANSLITERATE_MODE_ITEM(NAME) { #NAME, &FilledTemplateConverter##NAME::Create },
	TRANSLITERATE_MODE_ITEMS_X_MACRO
#undef TRANSLITERATE_MODE_ITEM
};

std::shared_ptr<IFillTemplateConverter> CreateFilledTemplateConverter(const ISettings& settings)
{
	if (auto converter = FindSecond(TRANSLITERATE_MODES, settings.Get(EXPORT_TRANSLITERATE_MODE_KEY, QString {}).toStdString().data(), TRANSLITERATE_MODES[0].second, PszComparer {})(); converter->IsValid())
		return converter;

	return std::make_shared<FilledTemplateConverterNone>();
}

} // namespace

struct LogicFactory::Impl final
{
	Hypodermic::Container&                      container;
	std::shared_ptr<AbstractTreeViewController> controllers[static_cast<size_t>(ItemType::Last)];
	std::vector<std::shared_ptr<ITemporaryDir>> temporaryDirs;
	std::shared_ptr<ITemporaryDir>              singleTemporaryDir;

	std::mutex                           progressControllerGuard;
	std::shared_ptr<IProgressController> progressController;
	std::unordered_map<QString, QString> genreParents;

	explicit Impl(Hypodermic::Container& container)
		: container(container)
	{
	}

	void UpdateGenreParents()
	{
		if (!genreParents.empty())
			return;

		const auto databaseProvider = container.resolve<IDatabaseProvider>();
		const auto db               = databaseProvider->GetDatabase();
		genreParents                = Genre::CreateGenreParentsMap(*db);
	}
};

LogicFactory::LogicFactory(Hypodermic::Container& container)
	: m_impl { std::make_unique<Impl>(container) }
{
	PLOGV << "LogicFactory created";
}

LogicFactory::~LogicFactory()
{
	PLOGV << "LogicFactory destroyed";
}

std::shared_ptr<ITreeViewController> LogicFactory::GetTreeViewController(const ItemType type) const
{
	assert(static_cast<size_t>(type) < std::size(m_impl->controllers));
	auto& controller = m_impl->controllers[static_cast<size_t>(type)];
	if (!controller)
	{
		switch (type)
		{
			case ItemType::Books:
				controller = m_impl->container.resolve<TreeViewControllerBooks>();
				break;

			case ItemType::Navigation:
				controller = m_impl->container.resolve<TreeViewControllerNavigation>();
				break;

			default:
				return assert(false && "unexpected type"), nullptr;
		}
	}

	return controller;
}

std::shared_ptr<ArchiveParser> LogicFactory::CreateArchiveParser() const
{
	return m_impl->container.resolve<ArchiveParser>();
}

std::unique_ptr<Util::IExecutor> LogicFactory::GetExecutor(Util::ExecutorInitializer initializer) const
{
	return Util::ExecutorFactory::Create(Util::ExecutorImpl::Async, std::move(initializer));
}

std::shared_ptr<IGroupController> LogicFactory::CreateGroupController() const
{
	return m_impl->container.resolve<IGroupController>();
}

std::shared_ptr<IBookSearchController> LogicFactory::CreateSearchController() const
{
	return m_impl->container.resolve<IBookSearchController>();
}

std::shared_ptr<IBooksContextMenuProvider> LogicFactory::CreateBooksContextMenuProvider() const
{
	return m_impl->container.resolve<IBooksContextMenuProvider>();
}

std::shared_ptr<IUserDataController> LogicFactory::CreateUserDataController() const
{
	return m_impl->container.resolve<IUserDataController>();
}

std::shared_ptr<IBooksExtractor> LogicFactory::CreateBooksExtractor() const
{
	return m_impl->container.resolve<IBooksExtractor>();
}

std::shared_ptr<IInpxGenerator> LogicFactory::CreateInpxGenerator() const
{
	return m_impl->container.resolve<InpxGenerator>();
}

std::shared_ptr<IUpdateChecker> LogicFactory::CreateUpdateChecker() const
{
	return m_impl->container.resolve<IUpdateChecker>();
}

std::shared_ptr<ICollectionCleaner> LogicFactory::CreateCollectionCleaner() const
{
	return m_impl->container.resolve<ICollectionCleaner>();
}

std::shared_ptr<IOpdsController> LogicFactory::CreateOpdsController() const
{
	return m_impl->container.resolve<IOpdsController>();
}

std::shared_ptr<IFillTemplateConverter> LogicFactory::CreateFillTemplateConverter(const bool needStub) const
{
	const auto settings = m_impl->container.resolve<ISettings>();
	return needStub ? FilledTemplateConverterNone::Create() : CreateFilledTemplateConverter(*settings);
}

std::shared_ptr<const Util::IBookHasher> LogicFactory::CreateBookHasher() const
{
	return m_impl->container.resolve<Util::IBookHasher>();
}

std::shared_ptr<ISettings> LogicFactory::CreateSettingsStub() const
{
	return SettingsFactory::CreateStub();
}

std::shared_ptr<ISettings> LogicFactory::CreateSettingsDecorator(std::shared_ptr<ISettings> settings, std::unordered_map<QString, QVariant> replacement) const
{
	return SettingsFactory::CreateDecorator(std::move(settings), std::move(replacement));
}

std::shared_ptr<Zip::ProgressCallback> LogicFactory::CreateZipProgressCallback(std::shared_ptr<IProgressController> progressController) const
{
	m_impl->progressControllerGuard.lock();
	m_impl->progressController = std::move(progressController);
	return m_impl->container.resolve<ZipProgressCallback>();
}

std::shared_ptr<ILogicFactory::ITemporaryDir> LogicFactory::CreateTemporaryDir(const bool singleInstance) const
{
	if (!singleInstance)
		return m_impl->temporaryDirs.emplace_back(std::make_shared<QTemporaryDirWrapper>());

	if (!m_impl->singleTemporaryDir)
		m_impl->singleTemporaryDir = std::make_shared<SingleTemporaryDir>();

	return m_impl->singleTemporaryDir;
}

std::shared_ptr<ILogicFactory::ITemporaryDir> LogicFactory::CreateTemporaryDir(const QString& path) const
{
	return std::make_shared<QDirWrapper>(path);
}

std::unique_ptr<RestAPI::IConnection> LogicFactory::CreateRestAPIConnection(std::string address, RestAPI::IConnection::Headers headers) const
{
	return RestAPI::CreateQtConnection(std::move(address), std::move(headers));
}

Util::ExtractedBooks LogicFactory::GetExtractedBooks(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList) const
{
	if (!index.isValid() && indexList.isEmpty())
		return {};

	m_impl->UpdateGenreParents();
	Util::ExtractedBooks books;

	const std::vector<int> roles { Role::Id, Role::Folder, Role::FileName, Role::Size, Role::AuthorFull, Role::Series, Role::SeqNumber, Role::Title, Role::Genre, Role::LibID, Role::Lang };
	const auto             selected = GetSelectedBookIds(model, index, indexList, roles);
	std::ranges::transform(selected, std::back_inserter(books), [&](auto&& book) {
		assert(book.size() == roles.size());
		auto                genres = book[8].split(", ", Qt::SkipEmptyParts);
		Util::ExtractedBook result { .id        = book[0].toLongLong(),
		                             .folder    = std::move(book[1]),
		                             .file      = std::move(book[2]),
		                             .size      = book[3].toLongLong(),
		                             .author    = std::move(book[4]),
		                             .series    = std::move(book[5]),
		                             .seqNumber = book[6].toInt(),
		                             .title     = std::move(book[7]),
		                             .genre     = genres.isEmpty() ? QString {} : std::move(genres.front()),
		                             .libId     = book[9].toLongLong(),
		                             .lang      = book[10] };

		for (auto genre = result.genre; !genre.isEmpty(); genre = [&] {
				 const auto it = m_impl->genreParents.find(genre);
				 return it != m_impl->genreParents.end() ? it->second : QString {};
			 }())
			result.genreTree.push_front(genre);

		return result;
	});

	return books;
}

Util::ExtractedBook LogicFactory::GetCurrentExtractedBook() const
{
	auto controller = GetTreeViewController(ItemType::Books);
	auto books      = GetExtractedBooks(controller->GetModel(), controller->GetCurrentIndex(), {});
	return books.empty() ? Util::ExtractedBook {} : std::move(books.front());
}

void LogicFactory::FindBook(const NavigationMode navigationMode, const QString& navigationId, const long long bookId) const
{
	const auto  settings   = m_impl->container.resolve<ISettings>();
	const auto& collection = m_impl->container.resolve<const ICollectionProvider>()->GetActiveCollection();

	if (bookId > 0)
		settings->Set(QString(Constant::Settings::RECENT_NAVIGATION_ID_KEY).arg(collection.id, Loc::Books, ""), bookId);

	const auto navigationController = GetTreeViewController(ItemType::Navigation);

	if (navigationController->GetModeIndex() == static_cast<int>(navigationMode) && navigationController->GetNavigationId() == navigationId)
	{
		const auto booksController = GetTreeViewController(ItemType::Books);
		booksController->RestoreCurrentId();
		return;
	}

	const auto* navigationName = NAVIGATION_NAMES[static_cast<size_t>(navigationMode)].first;

	if (!navigationId.isEmpty())
		settings->Set(QString(Constant::Settings::RECENT_NAVIGATION_ID_KEY).arg(collection.id, QString("%1/").arg(Loc::NAVIGATION), navigationName), navigationId);

	navigationController->SetMode(navigationName);
}

std::shared_ptr<IProgressController> LogicFactory::GetProgressController() const
{
	auto result = std::move(m_impl->progressController);
	m_impl->progressControllerGuard.unlock();
	return result;
}

bool LogicFactory::StartDetachedProcess(const QString& process, const QStringList& args) const
{
	return QProcess::startDetached(process, args);
}

bool LogicFactory::StartReader(const QString& process, const QString& fileName, std::shared_ptr<ITemporaryDir> temporaryDir, QObject* parent) const
{
	const auto* reader = new ReaderProcess(process, fileName, std::move(temporaryDir), parent);
	return reader->IsStarted();
}
