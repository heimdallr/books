#include "CollectionController.h"

#include <thread>

#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>

#include "fnd/ScopedCall.h"
#include "fnd/observable.h"

#include "interface/constants/ProductConstant.h"
#include "interface/localization.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IUserDataController.h"
#include "interface/ui/dialogs/IAddCollectionDialog.h"

#include "inpx/InpxConstant.h"
#include "inpx/inpx.h"
#include "platform/StrUtil.h"
#include "util/files.h"

#include "CollectionImpl.h"
#include "log.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

constexpr int MAX_OVERWRITE_CONFIRM_COUNT = 10;

constexpr auto SAVE_USER_DATA_KEY = "ui/removeCollectionSaveUserData";

struct NeedSaveUserData
{
	enum
	{
		Ask,
		Yes,
		No,
	};
};

constexpr auto CONTEXT                          = "CollectionController";
constexpr auto CONFIRM_OVERWRITE_DATABASE       = QT_TRANSLATE_NOOP("CollectionController", "The existing database file will be overwritten. Continue?");
constexpr auto CONFIRM_REMOVE_COLLECTION        = QT_TRANSLATE_NOOP("CollectionController", "Are you sure you want to delete the collection?");
constexpr auto CONFIRM_REMOVE_DATABASE          = QT_TRANSLATE_NOOP("CollectionController", "Delete collection database as well?");
constexpr auto CANNOT_WRITE_TO_DATABASE         = QT_TRANSLATE_NOOP("CollectionController", "No write access to %1");
constexpr auto SAVE_USER_DATA                   = QT_TRANSLATE_NOOP("CollectionController", "Keep your user data?");
constexpr auto DO_NOT_ASK_ANYMORE               = QT_TRANSLATE_NOOP("CollectionController", "Don't ask anymore");
constexpr auto ERROR                            = QT_TRANSLATE_NOOP("CollectionController", "The collection was not %1 due to errors. See log.");
constexpr auto YES_WORD                         = QT_TRANSLATE_NOOP("CollectionController", "Yes");
constexpr auto NO_WORD                          = QT_TRANSLATE_NOOP("CollectionController", "No");
constexpr auto DISCARD                          = QT_TRANSLATE_NOOP("CollectionController", "Discard");
constexpr auto RECREATE                         = QT_TRANSLATE_NOOP("CollectionController", "Recreate collection");
constexpr auto BAD_ARCHIVES_DETECTED            = QT_TRANSLATE_NOOP("CollectionController", "Corrupted archives detected:\n%1");
constexpr auto COLLECTION_UPDATED               = QT_TRANSLATE_NOOP("CollectionController", "Looks like the collection has been updated. Apply changes?");
constexpr auto COLLECTION_UPDATE_ACTION_CREATED = QT_TRANSLATE_NOOP("CollectionController", "created");
constexpr auto COLLECTION_UPDATE_ACTION_UPDATED = QT_TRANSLATE_NOOP("CollectionController", "updated");
constexpr auto COLLECTION_UPDATE_RESULT_GENRES  = QT_TRANSLATE_NOOP("CollectionController", "<tr><td>Genres:</td><td align='right'>%1</td></tr>");
constexpr auto COLLECTION_NEED_RECREATE =
	QT_TRANSLATE_NOOP("CollectionController", "<p><p>Warning! A change to previous data was detected, it is recommended to recreate the collection again. Don't forget to save user data</p></p>");
constexpr auto NO_UPDATES_FOUND         = QT_TRANSLATE_NOOP("CollectionController", "No updates found");
constexpr auto COLLECTION_UPDATE_RESULT = QT_TRANSLATE_NOOP("CollectionController", R"("%1" collection %2. Added:<p>
<table>
<tr><td>Archives:</td><td align='right'>%3</td></tr>
<tr><td>Authors:</td><td align='right'>%4</td></tr>
<tr><td>Series:</td><td align='right'>%5</td></tr>
<tr><td>Books:</td><td align='right'>%6</td></tr>
<tr><td>Keywords:</td><td align='right'>%7</td></tr>
%8
</table>%9)");

TR_DEF

} // namespace

class CollectionController::Impl final : public Observable<ICollectionsObserver>
{
	NON_COPY_MOVABLE(Impl)

public:
	Impl(
		std::weak_ptr<const ILogicFactory>   logicFactory,
		std::shared_ptr<ICollectionProvider> collectionProvider,
		std::shared_ptr<ISettings>           settings,
		std::shared_ptr<IUiFactory>          uiFactory,
		const std::shared_ptr<ITaskQueue>&   taskQueue
	)
		: m_logicFactory { std::move(logicFactory) }
		, m_collectionProvider { std::move(collectionProvider) }
		, m_settings { std::move(settings) }
		, m_uiFactory { std::move(uiFactory) }
		, m_taskQueue { taskQueue }
	{
		Register(m_collectionProvider.get());
	}

	~Impl() override
	{
		Unregister(m_collectionProvider.get());
	}

	Collections& GetCollections() noexcept
	{
		return m_collectionProvider->GetCollections();
	}

	const Collections& GetCollections() const noexcept
	{
		return m_collectionProvider->GetCollections();
	}

	[[nodiscard]] bool AddCollection(const std::filesystem::path& inpx = {})
	{
		const auto dialog = m_uiFactory->CreateAddCollectionDialog(inpx);
		const auto action = dialog->Exec();
		const auto mode   = Inpx::CreateCollectionMode::None | (dialog->AddUnIndexedBooks() ? Inpx::CreateCollectionMode::AddUnIndexedFiles : Inpx::CreateCollectionMode::None)
		                  | (dialog->MarkUnIndexedBooksAsDeleted() ? Inpx::CreateCollectionMode::MarkUnIndexedFilesAsDeleted : Inpx::CreateCollectionMode::None)
		                  | (dialog->ScanUnIndexedFolders() ? Inpx::CreateCollectionMode::ScanUnIndexedFolders : Inpx::CreateCollectionMode::None)
		                  | (dialog->SkipLostBooks() ? Inpx::CreateCollectionMode::SkipLostBooks : Inpx::CreateCollectionMode::None)
		                  | (dialog->LoadAnnotations() ? Inpx::CreateCollectionMode::LoadAnnotations : Inpx::CreateCollectionMode::None);
		switch (action)
		{
			case IAddCollectionDialog::Result::CreateNew:
				return CreateNew(dialog->GetName(), dialog->GetDatabaseFileName(), dialog->GetArchiveFolder(), dialog->GetAdditionalFolder(), dialog->GetInpx(), dialog->GetDefaultArchiveType(), mode);

			case IAddCollectionDialog::Result::Add:
				return Add(dialog->GetName(), dialog->GetDatabaseFileName(), dialog->GetArchiveFolder(), dialog->GetAdditionalFolder(), dialog->GetInpx(), mode);

			default:
				break;
		}

		return false;
	}

	void CreateCollection(const Collection& collection)
	{
		std::ignore = CreateNew(
			collection.name,
			collection.GetDatabase(),
			collection.GetFolder(),
			collection.GetAdditionalFolder(),
			collection.GetInpx(),
			"7z",
			static_cast<Inpx::CreateCollectionMode>(collection.createCollectionMode)
		);
	}

	void RescanCollectionFolder()
	{
		const auto& collection = GetActiveCollection();
		auto&       parserRef  = CreateParser();
		auto [tmpDir, ini]     = Inpx::Parser::GetIniMap(collection.GetDatabase(), collection.GetFolder(), collection.GetAdditionalFolder(), collection.GetInpx(), true);
		auto callback          = [this, parser = &parserRef, tmpDir = std::move(tmpDir), name = collection.name](const Inpx::UpdateResult& updateResult) mutable {
            const ScopedCall parserResetGuard([this, parser] {
                RemoveParser(parser);
            });
            Perform(&ICollectionsObserver::OnNewCollectionCreating, false);
			ShowUpdateResult(updateResult, name, COLLECTION_UPDATE_ACTION_UPDATED);
			Perform(&ICollectionsObserver::OnActiveCollectionChanged);
		};
		Perform(&ICollectionsObserver::OnNewCollectionCreating, true);
		parserRef.RescanCollection(ini, static_cast<Inpx::CreateCollectionMode>(collection.createCollectionMode), std::move(callback));
	}

	void RemoveCollection()
	{
		if (m_uiFactory->ShowWarning(Tr(CONFIRM_REMOVE_COLLECTION), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
			return;

		SaveUserData();

		const auto& collection = GetActiveCollection();
		const auto  id         = collection.id;
		auto        db         = collection.GetDatabase();
		std::erase_if(m_collectionProvider->GetCollections(), [&](const auto& item) {
			return item->id == id;
		});
		CollectionImpl::Remove(*m_settings, id);

		if (m_uiFactory->ShowWarning(Tr(CONFIRM_REMOVE_DATABASE), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
		{
			ITaskQueue::Lock(m_taskQueue)->Enqueue([db = std::move(db)] {
				for (int i = 0; i < 20; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50)))
					if (QFile::remove(db) && !QFile::exists(db))
						return true;

				return false;
			});
		}

		if (m_collectionProvider->IsEmpty())
			return Perform(&ICollectionsObserver::OnActiveCollectionChanged);

		CollectionImpl::SetActive(*m_settings, m_collectionProvider->GetCollections().front()->id);
		Perform(&ICollectionsObserver::OnActiveCollectionChanged);
	}

	void SetActiveCollection(const QString& id)
	{
		CollectionImpl::SetActive(*m_settings, id);
		Perform(&ICollectionsObserver::OnActiveCollectionChanged);
	}

	bool OnInpxUpdateChecked(const Collection& updatedCollection)
	{
		switch (m_uiFactory->ShowCustomDialog(
			QMessageBox::Question,
			"",
			Tr(COLLECTION_UPDATED),
			{
				{   QMessageBox::ButtonRole::YesRole, Tr(YES_WORD) },
				{    QMessageBox::ButtonRole::NoRole,  Tr(NO_WORD) },
				{ QMessageBox::ButtonRole::ResetRole,  Tr(DISCARD) },
				{ QMessageBox::ButtonRole::ApplyRole, Tr(RECREATE) },
		},
			QMessageBox::ButtonRole::YesRole
		))
		{
			case QMessageBox::NoRole:
			case QMessageBox::RejectRole:
				break;

			case QMessageBox::YesRole:
				return UpdateCollection(updatedCollection), false;

			case QMessageBox::ResetRole:
				return CollectionImpl::Serialize(updatedCollection, *m_settings), false;

			case QMessageBox::ApplyRole:
				return true;

			default:
				assert(false && "unexpected button");
		}

		return false;
	}

	void AllowDestructiveOperation(const bool value)
	{
		assert(ActiveCollectionExists());
		auto& collection                        = m_collectionProvider->GetActiveCollection();
		collection.destructiveOperationsAllowed = value;
		CollectionImpl::Serialize(collection, *m_settings);
	}

	Collection& GetActiveCollection() noexcept
	{
		return m_collectionProvider->GetActiveCollection();
	}

	const Collection& GetActiveCollection() const noexcept
	{
		return m_collectionProvider->GetActiveCollection();
	}

	bool ActiveCollectionExists() const noexcept
	{
		return m_collectionProvider->ActiveCollectionExists();
	}

	bool IsCollectionNameExists(const QString& name) const
	{
		return m_collectionProvider->IsCollectionNameExists(name);
	}

	QString GetCollectionDatabaseName(const QString& databaseFileName) const
	{
		return m_collectionProvider->GetCollectionDatabaseName(databaseFileName);
	}

	auto GetInpxFiles(const QString& folder) const
	{
		return m_collectionProvider->GetInpxFiles(folder);
	}

	bool IsCollectionFolderHasInpx(const QString& folder) const
	{
		return m_collectionProvider->IsCollectionFolderHasInpx(folder);
	}

	QString GetActiveCollectionId() const noexcept
	{
		return m_collectionProvider->GetActiveCollectionId();
	}

	QStringList GetCollectionStatistics(DB::IDatabase& db, const bool withAdditionalInfo) const
	{
		return m_collectionProvider->GetCollectionStatistics(db, withAdditionalInfo);
	}

private:
	void SaveUserData()
	{
		const auto needSaveUserData = m_settings->Get(SAVE_USER_DATA_KEY, NeedSaveUserData::Ask);
		if (needSaveUserData == NeedSaveUserData::No)
			return;

		if (needSaveUserData == NeedSaveUserData::Ask)
		{
			Util::DialogInitializer dialogInitializer { Tr(SAVE_USER_DATA), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes, Tr(DO_NOT_ASK_ANYMORE) };
			const auto              answer = m_uiFactory->ShowQuestion(dialogInitializer);
			if (dialogInitializer.checked && *dialogInitializer.checked == Qt::Checked)
				m_settings->Set(SAVE_USER_DATA_KEY, answer == QMessageBox::Yes ? NeedSaveUserData::Yes : NeedSaveUserData::No);
			if (answer != QMessageBox::Yes)
				return;
		}

		QEventLoop  eventLoop;
		auto        controller    = ILogicFactory::Lock(m_logicFactory)->CreateUserDataController();
		const auto& controllerRef = *controller;
		controllerRef.Backup(QDir(QDir::tempPath()).filePath(GetActiveCollectionId() + Constant::BACKUP_FILE_EXT), [&, controller = std::move(controller)](const bool ok, const QString& errorMessage) mutable {
			if (!ok)
			{
				PLOGE << errorMessage;
			}

			controller.reset();
			eventLoop.exit();
		});
		eventLoop.exec();
	}

	[[nodiscard]] bool
	CreateNew(QString name, QString dbOrigin, QString folderOrigin, QString additionalFolderOrigin, QString inpxOrigin, const QString& defaultArchiveType, const Inpx::CreateCollectionMode mode)
	{
		const auto db               = Util::ToAbsolutePath(dbOrigin);
		const auto folder           = Util::ToAbsolutePath(folderOrigin);
		const auto additionalFolder = Util::ToAbsolutePath(additionalFolderOrigin);
		const auto inpx             = Util::ToAbsolutePath(inpxOrigin);
		if (QFile(db).exists())
		{
			if (m_uiFactory->ShowWarning(Tr(CONFIRM_OVERWRITE_DATABASE), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::No)
				return ++m_overwriteConfirmCount < MAX_OVERWRITE_CONFIRM_COUNT ? AddCollection() : (Perform(&ICollectionsObserver::OnActiveCollectionChanged), false);

			PLOGW << db << " will be rewritten";
		}

		if (!QFile(db).open(QIODevice::WriteOnly))
		{
			(void)m_uiFactory->ShowWarning(Tr(CANNOT_WRITE_TO_DATABASE).arg(db), QMessageBox::Ok);
			return false;
		}

		auto& parserRef    = CreateParser();
		auto [tmpDir, ini] = Inpx::Parser::GetIniMap(db, folder, additionalFolder, inpx, true);
		ini.try_emplace(DEFAULT_ARCHIVE_TYPE, defaultArchiveType);

		ini.try_emplace(SET_DATABASE_VERSION_STATEMENT, IDatabaseProvider::GetDatabaseVersionStatement());
		auto callback = [this,
		                 name                   = std::move(name),
		                 dbOrigin               = std::move(dbOrigin),
		                 folderOrigin           = std::move(folderOrigin),
		                 additionalFolderOrigin = std::move(additionalFolderOrigin),
		                 inpxOrigin             = std::move(inpxOrigin),
		                 mode,
		                 parser       = &parserRef,
		                 tmpDirUnused = std::move(tmpDir)](const Inpx::UpdateResult& updateResult) mutable {
			const ScopedCall parserResetGuard([this, parser] {
				RemoveParser(parser);
			});
			Perform(&ICollectionsObserver::OnNewCollectionCreating, false);
			ShowUpdateResult(updateResult, name, COLLECTION_UPDATE_ACTION_CREATED);
			if (!updateResult.error)
				std::ignore = Add(std::move(name), std::move(dbOrigin), std::move(folderOrigin), std::move(additionalFolderOrigin), std::move(inpxOrigin), mode);
		};
		Perform(&ICollectionsObserver::OnNewCollectionCreating, true);
		parserRef.CreateNewCollection(std::move(ini), mode, std::move(callback));

		return true;
	}

	[[nodiscard]] bool Add(QString name, QString db, QString folder, QString additionalFolder, QString inpx, const Inpx::CreateCollectionMode mode)
	{
		CollectionImpl collection(std::move(name), std::move(db), std::move(folder), std::move(additionalFolder), std::move(inpx));
		collection.createCollectionMode = static_cast<int>(mode);
		CollectionImpl::Serialize(collection, *m_settings);
		auto& collections = m_collectionProvider->GetCollections();
		collections.push_back(std::make_unique<CollectionImpl>(std::move(collection)));
		SetActiveCollection(collections.back()->id);
		return true;
	}

	void UpdateCollection(const Collection& updatedCollection)
	{
		const auto& collection = GetActiveCollection();
		auto&       parserRef  = CreateParser();
		auto [tmpDir, ini]     = Inpx::Parser::GetIniMap(collection.GetDatabase(), collection.GetFolder(), collection.GetAdditionalFolder(), collection.GetInpx(), true);
		auto callback          = [this, parser = &parserRef, tmpDir = std::move(tmpDir), name = collection.name](const Inpx::UpdateResult& updateResult) mutable {
            if (updateResult.oldDataUpdateFound)
			{
				PLOGW << "Old indices changed. It is recommended to recreate the collection again.";
			}
            const ScopedCall parserResetGuard([this, parser] {
                RemoveParser(parser);
            });
            Perform(&ICollectionsObserver::OnNewCollectionCreating, false);
			ShowUpdateResult(updateResult, name, COLLECTION_UPDATE_ACTION_UPDATED);
			Perform(&ICollectionsObserver::OnActiveCollectionChanged);
		};
		Perform(&ICollectionsObserver::OnNewCollectionCreating, true);
		parserRef.UpdateCollection(ini, static_cast<Inpx::CreateCollectionMode>(updatedCollection.createCollectionMode), std::move(callback));
	}

	void ShowUpdateResult(const Inpx::UpdateResult& updateResult, const QString& name, const char* action)
	{
		if (updateResult.error)
			return m_uiFactory->ShowError(Tr(ERROR).arg(Tr(action)));

		if (!updateResult.badFolders.isEmpty())
			m_uiFactory->ShowWarning(Tr(BAD_ARCHIVES_DETECTED).arg(updateResult.badFolders.join('\n')));

		updateResult.folders == 0 ? m_uiFactory->ShowInfo(Tr(NO_UPDATES_FOUND))
		                          : m_uiFactory->ShowInfo(Tr(COLLECTION_UPDATE_RESULT)
		                                                      .arg(name)
		                                                      .arg(Tr(action))
		                                                      .arg(updateResult.folders)
		                                                      .arg(updateResult.authors)
		                                                      .arg(updateResult.series)
		                                                      .arg(updateResult.books)
		                                                      .arg(updateResult.keywords)
		                                                      .arg(updateResult.genres ? Tr(COLLECTION_UPDATE_RESULT_GENRES).arg(updateResult.genres) : "")
		                                                      .arg(updateResult.oldDataUpdateFound ? Tr(COLLECTION_NEED_RECREATE) : ""));
	}

	// A parser lives until the end of its callback. One still running when the controller is destroyed goes with it,
	// which stops its import before the process exits.
	Inpx::Parser& CreateParser()
	{
		return *m_parsers.emplace_back(std::make_unique<Inpx::Parser>());
	}

	void RemoveParser(const Inpx::Parser* parser)
	{
		std::erase_if(m_parsers, [parser](const auto& item) {
			return item.get() == parser;
		});
	}

private:
	std::weak_ptr<const ILogicFactory>                      m_logicFactory;
	PropagateConstPtr<ICollectionProvider, std::shared_ptr> m_collectionProvider;
	PropagateConstPtr<ISettings, std::shared_ptr>           m_settings;
	PropagateConstPtr<IUiFactory, std::shared_ptr>          m_uiFactory;
	std::weak_ptr<ITaskQueue>                               m_taskQueue;
	int                                                     m_overwriteConfirmCount { 0 };
	std::vector<std::unique_ptr<Inpx::Parser>>              m_parsers; // last: destroyed first
};

CollectionController::CollectionController(
	const std::shared_ptr<const ILogicFactory>& logicFactory,
	std::shared_ptr<ICollectionProvider>        collectionProvider,
	std::shared_ptr<ISettings>                  settings,
	std::shared_ptr<IUiFactory>                 uiFactory,
	const std::shared_ptr<ITaskQueue>&          taskQueue
)
	: m_impl(logicFactory, std::move(collectionProvider), std::move(settings), std::move(uiFactory), taskQueue)
{
	PLOGV << "CollectionController created";
}

CollectionController::~CollectionController()
{
	PLOGV << "CollectionController destroyed";
}

bool CollectionController::AddCollection(const std::filesystem::path& inpxDir)
{
	return m_impl->AddCollection(inpxDir);
}

void CollectionController::CreateCollection(const Collection& collection)
{
	m_impl->CreateCollection(collection);
}

void CollectionController::RescanCollectionFolder()
{
	m_impl->RescanCollectionFolder();
}

void CollectionController::RemoveCollection()
{
	m_impl->RemoveCollection();
}

bool CollectionController::IsEmpty() const noexcept
{
	return GetCollections().empty();
}

bool CollectionController::IsCollectionNameExists(const QString& name) const
{
	return m_impl->IsCollectionNameExists(name);
}

QString CollectionController::GetCollectionDatabaseName(const QString& databaseFileName) const
{
	return m_impl->GetCollectionDatabaseName(databaseFileName);
}

std::set<QString> CollectionController::GetInpxFiles(const QString& folder) const
{
	return m_impl->GetInpxFiles(folder);
}

bool CollectionController::IsCollectionFolderHasInpx(const QString& folder) const
{
	return m_impl->IsCollectionFolderHasInpx(folder);
}

Collections& CollectionController::GetCollections() noexcept
{
	return m_impl->GetCollections();
}

const Collections& CollectionController::GetCollections() const noexcept
{
	return m_impl->GetCollections();
}

Collection& CollectionController::GetActiveCollection() noexcept
{
	return m_impl->GetActiveCollection();
}

const Collection& CollectionController::GetActiveCollection() const noexcept
{
	return m_impl->GetActiveCollection();
}

bool CollectionController::ActiveCollectionExists() const noexcept
{
	return m_impl->ActiveCollectionExists();
}

QString CollectionController::GetActiveCollectionId() const noexcept
{
	return m_impl->GetActiveCollectionId();
}

QStringList CollectionController::GetCollectionStatistics(DB::IDatabase& db, const bool withAdditionalInfo) const
{
	return m_impl->GetCollectionStatistics(db, withAdditionalInfo);
}

void CollectionController::SetActiveCollection(const QString& id)
{
	m_impl->SetActiveCollection(id);
}

bool CollectionController::OnInpxUpdateChecked(const Collection& updatedCollection)
{
	return m_impl->OnInpxUpdateChecked(updatedCollection);
}

void CollectionController::AllowDestructiveOperation(const bool value)
{
	m_impl->AllowDestructiveOperation(value);
}

Collection::Ptr CollectionController::CreateCollection(QString name, QString database, QString folder, QString additionalFolder, QString inpx)
{
	return std::make_unique<CollectionImpl>(std::move(name), std::move(database), std::move(folder), std::move(additionalFolder), std::move(inpx));
}

void CollectionController::RegisterObserver(ICollectionsObserver* observer)
{
	m_impl->Register(observer);
}

void CollectionController::UnregisterObserver(ICollectionsObserver* observer)
{
	m_impl->Unregister(observer);
}
