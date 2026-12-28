#include "ReaderController.h"

#include <random>
#include <ranges>

#include <QFileInfo>

#include "fnd/ScopedCall.h"
#include "fnd/StrUtil.h"

#include "database/interface/ICommand.h"
#include "database/interface/IDatabase.h"
#include "database/interface/IQuery.h"
#include "database/interface/ITransaction.h"

#include "interface/constants/ExportStat.h"
#include "interface/constants/ModelRole.h"
#include "interface/constants/ObjectConnectionID.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/localization.h"

#include "platform/FileUtil.h"
#include "util/ImageRestore.h"
#include "util/ObjectsConnector.h"
#include "util/files.h"

#include "log.h"
#include "zip.h"

using namespace HomeCompa::Flibrary;
using namespace HomeCompa;

namespace {

constexpr auto CONTEXT                     = "ReaderController";
constexpr auto DIALOG_TITLE                = QT_TRANSLATE_NOOP("ReaderController", "Select %1 reader");
constexpr auto DIALOG_FILTER               = QT_TRANSLATE_NOOP("ReaderController", "Applications (*.exe)");
constexpr auto USE_DEFAULT                 = QT_TRANSLATE_NOOP("ReaderController", "Use the default reader?");
constexpr auto CANNOT_START_DEFAULT_READER = QT_TRANSLATE_NOOP("ReaderController", "Cannot start default reader. Will you specify the application manually?");
constexpr auto CANNOT_START_READER         = QT_TRANSLATE_NOOP("ReaderController", "'%1' not found. Will you specify another application?");
constexpr auto UNSUPPORTED                 = QT_TRANSLATE_NOOP("ReaderController", "Unsupported file type");
constexpr auto SELECT_FILE                 = QT_TRANSLATE_NOOP("ReaderController", "Specify the file to be read");

constexpr auto READER_KEY = "Reader/%1";
constexpr auto DIALOG_KEY = "Reader";
constexpr auto DEFAULT    = "default";

constexpr auto DEFAULT_FOLDER_KEY    = "Preferences/Export/readFolder";
constexpr auto FILENAME_TEMPLATE_KEY = "Preferences/Export/readFileNameTemplate";
constexpr auto EXPORT_ENCODING_KEY   = "Preferences/Export/Encoding/read";
constexpr auto AUTO_RATE             = "Preferences/Export/AutoRateOnRead";

TR_DEF

} // namespace

struct ReaderController::Impl
{
	const ReaderController&                                self;
	std::weak_ptr<const ILogicFactory>                     logicFactory;
	std::shared_ptr<ISettings>                             settings;
	std::shared_ptr<const Util::IImageRestorer>            imageRestorer;
	std::shared_ptr<const ICollectionProvider>             collectionProvider;
	std::shared_ptr<const IUiFactory>                      uiFactory;
	std::shared_ptr<const IDatabaseProvider>               databaseProvider;
	std::shared_ptr<const IDesktopServices>                desktopServices;
	std::shared_ptr<const IZipFactory>                     zipFactory;
	std::shared_ptr<const IFileSystemController>           fileSystemController;
	std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider;

	mutable std::random_device rd {};
	mutable std::mt19937       mt { rd() };

	Impl(
		const ReaderController&                                self,
		const std::shared_ptr<const ILogicFactory>&            logicFactory,
		std::shared_ptr<ISettings>                             settings,
		std::shared_ptr<const Util::IImageRestorer>            imageRestorer,
		std::shared_ptr<const ICollectionProvider>             collectionProvider,
		std::shared_ptr<const IUiFactory>                      uiFactory,
		std::shared_ptr<const IDatabaseProvider>               databaseProvider,
		std::shared_ptr<const IDesktopServices>                desktopServices,
		std::shared_ptr<const IZipFactory>                     zipFactory,
		std::shared_ptr<const IFileSystemController>           fileSystemController,
		std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider
	)
		: self { self }
		, logicFactory { logicFactory }
		, settings { std::move(settings) }
		, imageRestorer { std::move(imageRestorer) }
		, collectionProvider { std::move(collectionProvider) }
		, uiFactory { std::move(uiFactory) }
		, databaseProvider { std::move(databaseProvider) }
		, desktopServices { std::move(desktopServices) }
		, zipFactory { std::move(zipFactory) }
		, fileSystemController { std::move(fileSystemController) }
		, platformUtilProvider { std::move(platformUtilProvider) }
	{
	}

	void Read(const long long id, std::shared_ptr<ILogicFactory::ITemporaryDir> temporaryDir, QString fileName, const bool removeCurrentReader, const QString& error) const
	{
		if (!ReadImpl(std::move(temporaryDir), std::move(fileName), removeCurrentReader, error))
			return;

		const auto db          = databaseProvider->GetDatabaseWritable();
		const auto transaction = db->CreateTransaction();
		transaction->CreateQuery(ExportStat::INSERT_QUERY)->Execute(id, static_cast<int>(ExportStat::Type::Read));

		if (const auto autoRate = settings->Get(AUTO_RATE); autoRate.isValid())
		{
			transaction->CreateQuery(IDatabaseProvider::SET_USER_RATE_COMMAND)->Execute(id, autoRate.toInt());
			emit self.SetUserRate({ .ids = { id }, .column = BookItem::Column::UserRate, .value = autoRate.toString() });
		}

		transaction->Commit();
	}

	bool ReadImpl(std::shared_ptr<ILogicFactory::ITemporaryDir> temporaryDir, QString fileName, const bool removeCurrentReader, const QString& error) const
	{
		if (!error.isEmpty())
		{
			uiFactory->ShowError(error);
			return false;
		}

		assert(temporaryDir);

		if (fileName.isEmpty())
		{
			fileName = uiFactory->GetOpenFileName({}, Tr(SELECT_FILE), {}, temporaryDir->path());
			if (fileName.isEmpty())
				return false;
		}

		auto ext = QFileInfo(fileName).suffix();
		if (ext.isEmpty())
		{
			uiFactory->ShowError(Tr(UNSUPPORTED));
			return false;
		}

		auto key = QString(READER_KEY).arg(ext);
		if (removeCurrentReader)
			settings->Remove(key);

		auto reader = settings->Get(key).toString();

		const auto getReader = [&] {
			reader = uiFactory->GetOpenFileName(DIALOG_KEY, Tr(DIALOG_TITLE).arg(ext), Tr(DIALOG_FILTER));
			if (reader.isEmpty())
				return;

			if (settings->Get(Constant::Settings::PREFER_RELATIVE_PATHS, false))
				reader = Util::ToRelativePath(reader);
			settings->Set(key, reader);
		};

		if (reader.isEmpty())
		{
			if (platformUtilProvider->IsRegisteredExtension(ext))
				switch (uiFactory->ShowQuestion(Tr(USE_DEFAULT), QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes)) // NOLINT(clang-diagnostic-switch-enum)
				{
					case QMessageBox::Yes:
						settings->Set(key, (reader = DEFAULT));
						break;
					case QMessageBox::No:
						break;
					case QMessageBox::Cancel:
					default:
						return false;
				}

			if (reader.isEmpty())
			{
				getReader();
				if (reader.isEmpty())
					return false;
			}
		}

		if (reader == DEFAULT)
		{
			if (desktopServices->OpenUrl(QUrl::fromLocalFile(fileName)))
				return true;

			settings->Remove(key);
			if (uiFactory->ShowQuestion(Tr(CANNOT_START_DEFAULT_READER), QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes) != QMessageBox::Yes)
				return false;

			getReader();
			if (reader.isEmpty())
				return false;
		}

		reader = Util::ToAbsolutePath(reader);
		while (!fileSystemController->Exists(reader))
		{
			if (uiFactory->ShowQuestion(Tr(CANNOT_START_READER).arg(QFileInfo(reader).fileName()), QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes) != QMessageBox::Yes)
				return false;

			getReader();
			if (reader.isEmpty())
				return false;
		}

		assert(!reader.isEmpty());
		return ILogicFactory::Lock(logicFactory)->StartReader(reader, fileName, std::move(temporaryDir), uiFactory->GetParentObject());
	}

	QString GenerateFileName(const QString& fileName, const bool useFileNameTemplate) const
	{
		if (!useFileNameTemplate)
			return fileName;

		auto fileNameTemplate = settings->Get(FILENAME_TEMPLATE_KEY, QString {});
		if (fileNameTemplate.isEmpty())
			return fileName;

		fileNameTemplate.replace("%file_ext%", QFileInfo(fileName).suffix());
		fileNameTemplate.replace("%user_destination_folder%", "");

		const auto db = databaseProvider->GetDatabase();
		ILogicFactory::FillScriptTemplate(*db, fileNameTemplate, ILogicFactory::Lock(logicFactory)->GetCurrentExtractedBook());

		return fileNameTemplate;
	}

	QString Write(const ILogicFactory::ITemporaryDir& temporaryDir, QIODevice& stream, const QString& archive, const QString& fileName, const bool useFileNameTemplate) const
	{
		auto fileNameDst = temporaryDir.filePath(Platform::RemoveIllegalPathCharacters(GenerateFileName(fileName, useFileNameTemplate)));

		const auto settingsStub = ILogicFactory::Lock(logicFactory)->CreateSettingsStub();

		const auto bytes = imageRestorer->PrepareToExport(stream, archive, fileName, *settingsStub, settings->Get(EXPORT_ENCODING_KEY, QString {}));
		if (fileSystemController->Read(fileNameDst) == bytes)
			return fileNameDst;

		std::ignore = fileSystemController->Write(fileNameDst, bytes);

		return fileNameDst;
	}

	QString Extract(const ILogicFactory::ITemporaryDir& temporaryDir, const QString& archive, QString& fileName) const
	{
		try
		{
			const auto zip    = zipFactory->ReadFile(archive);
			const auto stream = zip->Read(fileName);

			if (fileName.endsWith(".epub", Qt::CaseInsensitive) || !Zip::IsArchive(Platform::RemoveIllegalPathCharacters(fileName)))
			{
				fileName = Write(temporaryDir, stream->GetStream(), archive, fileName, true);
				return {};
			}

			const auto  subZip   = zipFactory->ReadStream(stream->GetStream());
			auto        fileList = subZip->GetFileNameList();
			QStringList filesWithReader;
			std::ranges::transform(fileList, fileList.begin(), [&](const auto& archiveFileName) {
				if (auto ext = QFileInfo(archiveFileName).suffix(); !ext.isEmpty())
				{
					auto key = QString(READER_KEY).arg(ext);
					if (auto reader = settings->Get(key).toString(); !reader.isEmpty())
						filesWithReader << archiveFileName;
				}

				const auto subStream = subZip->Read(archiveFileName);
				return Write(temporaryDir, subStream->GetStream(), archive, archiveFileName, fileList.size() == 1);
			});

			if (fileList.size() == 1)
				fileName = temporaryDir.filePath(fileList.front());
			else if (filesWithReader.size() == 1)
				fileName = temporaryDir.filePath(filesWithReader.front());
			else
				fileName.clear();
		}
		catch (const std::exception& ex)
		{
			return ex.what();
		}

		return {};
	}
};

ReaderController::ReaderController(
	const std::shared_ptr<const ILogicFactory>&            logicFactory,
	std::shared_ptr<ISettings>                             settings,
	std::shared_ptr<const Util::IImageRestorer>            imageRestorer,
	std::shared_ptr<const ICollectionProvider>             collectionProvider,
	std::shared_ptr<const IUiFactory>                      uiFactory,
	std::shared_ptr<const IDatabaseProvider>               databaseProvider,
	std::shared_ptr<const IDesktopServices>                desktopServices,
	std::shared_ptr<const IZipFactory>                     zipFactory,
	std::shared_ptr<const IFileSystemController>           fileSystemController,
	std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider
)
	: m_impl(
		  *this,
		  logicFactory,
		  std::move(settings),
		  std::move(imageRestorer),
		  std::move(collectionProvider),
		  std::move(uiFactory),
		  std::move(databaseProvider),
		  std::move(desktopServices),
		  std::move(zipFactory),
		  std::move(fileSystemController),
		  std::move(platformUtilProvider)
	  )
{
	Util::ObjectsConnector::registerEmitter(ObjectConnectorID::SET_BOOKS_COLUMN_VALUE, this, SIGNAL(SetUserRate(const SetForIdsArg&)), true);
	PLOGV << "ReaderController created";
}

ReaderController::~ReaderController()
{
	PLOGV << "ReaderController destroyed";
}

void ReaderController::Read(long long id) const
{
	const auto removeCurrentReader = !!(m_impl->uiFactory->GetKeyboardModifiers() & (Qt::ShiftModifier | Qt::AltModifier | Qt::ControlModifier));

	m_impl->databaseProvider->Execute({ "Get archive and file names", [this, id, removeCurrentReader](DB::IDatabase& db) mutable {
										   auto [folderName, fileName] = [&] {
											   const auto query = db.CreateQuery("select f.FolderTitle, b.FileName||b.Ext from Books b join Folders f on f.FolderID = b.FolderID where b.BookID = ?");
											   query->Execute(id);
											   assert(!query->Eof());
											   return query->Get<QString, QString>();
										   }();

										   auto archive      = QString("%1/%2").arg(m_impl->collectionProvider->GetActiveCollection().GetFolder(), folderName);
										   auto temporaryDir = [this] {
											   const auto logicFactory = ILogicFactory::Lock(m_impl->logicFactory);
											   if (const auto folder = m_impl->settings->Get(DEFAULT_FOLDER_KEY); folder.isValid())
												   return logicFactory->CreateTemporaryDir(folder.toString());
											   return logicFactory->CreateTemporaryDir(true);
										   }();
										   auto error = m_impl->Extract(*temporaryDir, archive, fileName);
										   return [this, id, fileName = std::move(fileName), temporaryDir = std::move(temporaryDir), removeCurrentReader, error = std::move(error)](size_t) mutable {
											   m_impl->Read(id, std::move(temporaryDir), std::move(fileName), removeCurrentReader, error);
										   };
									   } });
}

void ReaderController::ReadRandomBook(QString lang) const
{
	m_impl->databaseProvider->Execute({ "Get books for language", [this, lang = std::move(lang)](DB::IDatabase& db) {
										   std::function<void(size_t)> result { [](size_t) {
										   } };

										   const auto query = db.CreateQuery("select b.BookID from Books b join Folders f on f.FolderID = b.FolderID where b.Lang = ?", lang);

										   const auto allBooks = *query | std::views::transform([](auto& item) {
											   return item.template Get<long long>(0);
										   }) | std::ranges::to<std::vector>();

										   if (allBooks.empty())
											   return result;

										   std::uniform_int_distribution<size_t> distribution(0, allBooks.size() - 1);
										   const auto                            n = distribution(m_impl->mt);

										   result = [this, id = allBooks[n]](size_t) mutable {
											   Read(id);
										   };

										   return result;
									   } });
}
