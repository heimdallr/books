#include "UpdateChecker.h"

#include <QTimer>
#include <QUuid>

#include "interface/localization.h"

#include "network/network/downloader.h"
#include "network/rest/api/github/Release.h"
#include "network/rest/api/github/Requester.h"
#include "util/IExecutor.h"
#include "version/AppVersion.h"

#include "log.h"

#include "config/version.h"

using namespace HomeCompa;
using namespace Flibrary;
using namespace RestAPI;
using namespace Github;

namespace {

constexpr auto DISCARDED_UPDATE_KEY  = "Update/SkippedVersion";
constexpr auto LAST_UPDATE_CHECK_KEY = "Update/LastCheck";
constexpr auto DIALOG_KEY            = "Installer";

constexpr auto CONTEXT             = "UpdateChecker";
constexpr auto INSTALL             = QT_TRANSLATE_NOOP("UpdateChecker", "Install %1");
constexpr auto DOWNLOAD            = QT_TRANSLATE_NOOP("UpdateChecker", "Download");
constexpr auto SKIP                = QT_TRANSLATE_NOOP("UpdateChecker", "Skip");
constexpr auto CANCEL              = QT_TRANSLATE_NOOP("UpdateChecker", "Cancel");
constexpr auto RELEASED            = QT_TRANSLATE_NOOP("UpdateChecker", "%1 released!<br/><a href='%2'><font size='%3px'>Visit release page</font></a>");
constexpr auto INSTALLER_FOLDER    = QT_TRANSLATE_NOOP("UpdateChecker", "Select folder for app installer");
constexpr auto START_INSTALLER     = QT_TRANSLATE_NOOP("UpdateChecker", "Run the installer?");
constexpr auto CHECK_FAILED        = QT_TRANSLATE_NOOP("UpdateChecker", "Update check failed");
constexpr auto VERSION_ACTUAL      = QT_TRANSLATE_NOOP("UpdateChecker", "Current version %1 is actual");
constexpr auto VERSION_MIRACLE     = QT_TRANSLATE_NOOP("UpdateChecker", "Last version %1, your version %2. Did a miracle happen?");
constexpr auto INSTALLER_NOT_FOUND = QT_TRANSLATE_NOOP("UpdateChecker", "Something strange, the installer file is missing. Visit download page?");
constexpr auto CANNOT_OPEN_WRITE   = QT_TRANSLATE_NOOP("UpdateChecker", "Cannot write to '%1'");

TR_DEF

enum class CheckResultInternal
{
	Error,
	Discard,
	NeedUpdate,
	Actual,
	MoreActual,
};

bool Reinstall(const Util::IApplication& app, const IFileSystemController& fileSystemController, const IDesktopServices& desktopServices, const QString& fileName, const char* batchText)
{
	const auto batchFileName = QDir::toNativeSeparators(QString("%1/%2-setup-%3.bat").arg(app.GetTemporaryDir(), PRODUCT_ID, QUuid::createUuid().toString(QUuid::StringFormat::Id128)));
	{
		const auto bytes =
			QString(batchText).arg(PRODUCT_UID, QDir::toNativeSeparators(fileName), batchFileName, batchFileName + ".log", QDir::toNativeSeparators(app.AppFilePath())).replace('\x0A', "\x0D\x0A").toUtf8();
		if (fileSystemController.Write(batchFileName, bytes) != bytes.size())
		{
			PLOGE << "Cannot write to " << batchFileName;
			return false;
		}
	}

	return desktopServices.OpenUrl(QUrl::fromLocalFile(batchFileName));
}

bool ReinstallMsi(const Util::IApplication& app, const IFileSystemController& fileSystemController, const IDesktopServices& desktopServices, const QString& fileName)
{
	static constexpr auto batchText = R"(start "" /wait MsiExec.exe /x{%1} /passive /norestart /log "%4"
start "" /wait MsiExec.exe /i "%2" /passive /norestart /log "%4"
start "" "%5"
del "%2" >> "%4"
del "%3" >> "%4"
)";

	return Reinstall(app, fileSystemController, desktopServices, fileName, batchText);
}

} // namespace

class UpdateChecker::Impl final : public IClient
{
public:
	Impl(
		const std::shared_ptr<const ILogicFactory>&            logicFactory,
		std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider,
		std::shared_ptr<const Util::IApplication>              application,
		std::shared_ptr<const Util::IUiFactory>                uiFactory,
		std::shared_ptr<const IDesktopServices>                desktopServices,
		std::shared_ptr<const IFileSystemController>           fileSystemController,
		std::shared_ptr<Network::IDownloader>                  downloader,
		std::shared_ptr<ISettings>                             settings,
		std::shared_ptr<IProgressController>                   progressController
	)
		: m_logicFactory { logicFactory }
		, m_platformUtilProvider { std::move(platformUtilProvider) }
		, m_application { std::move(application) }
		, m_uiFactory { std::move(uiFactory) }
		, m_desktopServices { std::move(desktopServices) }
		, m_fileSystemController { std::move(fileSystemController) }
		, m_downloader { std::move(downloader) }
		, m_settings { std::move(settings) }
		, m_progressController { std::move(progressController) }
	{
	}

	void CheckForUpdate(std::shared_ptr<IClient> client, const bool force, Callback callback)
	{
		if (!force && !NeedCheckUpdate())
			return callback(CheckResult::TooEarly);

		m_callback = std::move(callback);

		std::shared_ptr executor = ILogicFactory::Lock(m_logicFactory)->GetExecutor();
		(*executor)({ "Check for app updates", [this, executor, client = std::move(client), force](auto&) mutable {
						 Requester requester { ILogicFactory::Lock(m_logicFactory)->CreateRestAPIConnection("https://api.github.com") };
						 requester.GetLatestRelease(client, "heimdallr", "books");
						 const auto checkResult = Check(force);

						 return [this, executor = std::move(executor), force, checkResult](size_t) mutable {
							 QTimer::singleShot(0, &m_timerContext, [&, force, checkResult] {
								 ShowMessage(force, checkResult);
							 });
							 executor.reset();
						 };
					 } });
	}

private: // IClient
	void HandleLatestRelease(const Release& release) override
	{
		m_release = release;
	}

private:
	bool NeedCheckUpdate()
	{
		const auto currentDateTime = QDateTime::currentDateTime();
		if (const auto lastCheckVar = m_settings->Get(LAST_UPDATE_CHECK_KEY); lastCheckVar.isValid())
			if (const auto lastCheckDateTime = QDateTime::fromString(lastCheckVar.toString(), Qt::ISODate); lastCheckDateTime.isValid() && lastCheckDateTime > currentDateTime.addDays(-1))
				return false;

		m_settings->Set(LAST_UPDATE_CHECK_KEY, currentDateTime.toString(Qt::ISODate));
		return true;
	}

	CheckResultInternal Check(const bool force)
	{
		m_nameSplitted = m_release.name.split(' ', Qt::SkipEmptyParts);
		if (m_nameSplitted.size() != 2)
			return CheckResultInternal::Error;

		if (!force && m_settings->Get(DISCARDED_UPDATE_KEY, -1) == m_release.id)
			return CheckResultInternal::Discard;

		const auto latestVersion = AppVersion::FromString(m_nameSplitted.back());
		PLOGD << "latest version: " << latestVersion.ToString(3);
		if (latestVersion.major < 0 || latestVersion.minor < 0 || latestVersion.patch < 0)
			return CheckResultInternal::Error;

		const auto currentVersion = AppVersion::Current();
		PLOGD << "current version: " << currentVersion.ToString(3);

		const auto compareResult = Compare(currentVersion, latestVersion, 3);

		return compareResult < 0 ? CheckResultInternal::NeedUpdate : compareResult > 0 ? CheckResultInternal::MoreActual : CheckResultInternal::Actual;
	}

private:
	void ShowMessage(const bool force, const CheckResultInternal checkResult)
	{
		QString message;
		auto    result = CheckResult::Actual;
		switch (checkResult)
		{
			case CheckResultInternal::NeedUpdate:
				PLOGI << "need update";
				return ShowUpdateMessage();

			case CheckResultInternal::Error:
				PLOGI << "check error";
				message = Tr(CHECK_FAILED);
				result  = CheckResult::Error;
				break;

			case CheckResultInternal::Discard:
				PLOGI << "update discarded";
				return m_callback(CheckResult::Discarded);

			case CheckResultInternal::Actual:
				PLOGI << "version actual";
				message = Tr(VERSION_ACTUAL).arg(PRODUCT_VERSION);
				break;

			case CheckResultInternal::MoreActual:
				PLOGI << "miracle happened";
				message = Tr(VERSION_MIRACLE).arg(m_nameSplitted.back()).arg(PRODUCT_VERSION);
				result  = CheckResult::MoreActual;
				break;
		}

		if (force)
			m_uiFactory->ShowInfo(message);

		m_callback(result);
	}

	void ShowUpdateMessage()
	{
		const auto& installer = m_application->GetInstallerDescription();

		std::vector<std::pair<QMessageBox::ButtonRole, QString>> buttons;
		if (!m_release.assets.empty() && !m_release.assets.front().browser_download_url.isEmpty())
		{
			if (installer.installable)
				buttons.emplace_back(QMessageBox::AcceptRole, Tr(INSTALL).arg(m_release.name));
			buttons.emplace_back(QMessageBox::DestructiveRole, Tr(DOWNLOAD));
		}

		static constexpr std::pair<QMessageBox::ButtonRole, const char*> buttonSettings[] {
			{ QMessageBox::ActionRole,   SKIP },
			{ QMessageBox::RejectRole, CANCEL },
		};
		buttons.reserve(buttons.size() + std::size(buttonSettings));
		std::ranges::transform(buttonSettings, std::back_inserter(buttons), [](auto item) {
			return std::make_pair(item.first, Tr(item.second));
		});

		switch (m_uiFactory->ShowCustomDialog( // NOLINT(clang-diagnostic-switch-enum)
			QMessageBox::Information,
			Loc::Tr(Loc::Ctx::COMMON, Loc::WARNING),
			Tr(RELEASED).arg(m_release.name, m_release.html_url).arg(m_uiFactory->GetParentWidgetFontSize() * 9 / 10),
			buttons,
			buttons.front().first,
			m_release.whatsNew.join("\n")))
		{
			case QMessageBox::AcceptRole:
				return Download(true);
			case QMessageBox::DestructiveRole:
				return Download();
			case QMessageBox::ActionRole:
				m_settings->Set(DISCARDED_UPDATE_KEY, static_cast<qlonglong>(m_release.id));
				break;
			default:
				break;
		}

		m_callback(CheckResult::Skipped);
	}

	void Download(const bool silent = false)
	{
		const auto installer = m_application->GetInstallerDescription();
		const auto it        = std::ranges::find_if(m_release.assets, [this, installer](const Asset& asset) {
			if (asset.browser_download_url.isEmpty() || !asset.name.startsWith(PRODUCT_ID, Qt::CaseInsensitive) || !asset.name.contains(m_platformUtilProvider->GetPlatformName()))
				return false;

			const auto ext = QFileInfo(asset.name).suffix();
			return ext.compare(installer.ext, Qt::CaseInsensitive) == 0;
		});
		if (it == m_release.assets.end())
		{
			if (m_uiFactory->ShowWarning(Tr(INSTALLER_NOT_FOUND), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes)
				std::ignore = m_desktopServices->OpenUrl(m_release.html_url);
			return m_callback(CheckResult::NotFound);
		}

		auto downloadFolder = silent ? m_application->GetTemporaryDir() : m_uiFactory->GetExistingDirectory(DIALOG_KEY, Tr(INSTALLER_FOLDER));
		if (downloadFolder.isEmpty())
			return m_callback(CheckResult::NotSaved);

		auto            downloadFileName = QString("%1/%2").arg(downloadFolder, it->name);
		std::shared_ptr file             = m_fileSystemController->Create(downloadFileName);
		if (!file->open(QIODevice::WriteOnly))
		{
			PLOGE << "Cannot write to " << downloadFileName;
			m_uiFactory->ShowError(Tr(CANNOT_OPEN_WRITE));
			return m_callback(CheckResult::CannotSave);
		}

		m_downloader->Download(
			it->browser_download_url,
			*file,
			[this, silent, installer, file, downloadFolder = std::move(downloadFolder), downloadFileName = std::move(downloadFileName)](size_t, const int code, const QString& error) mutable {
				file->close();
				file.reset();
				if (code != 0)
				{
					std::ignore = m_fileSystemController->Remove(downloadFileName);
					if (!error.isEmpty())
						std::ignore = m_uiFactory->ShowWarning(error);
					return m_callback(CheckResult::DownloadCancelled);
				}

				const auto startInstaller =
					code == 0
			        && (silent || installer.type == Util::InstallerType::wix
			            || (installer.type == Util::InstallerType::exe && m_uiFactory->ShowQuestion(Tr(START_INSTALLER), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes));

				QTimer::singleShot(
					0,
					&m_timerContext,
					[uiFactory            = m_uiFactory,
					 desktopServices      = m_desktopServices,
					 logicFactory         = ILogicFactory::Lock(m_logicFactory),
					 application          = m_application,
					 fileSystemController = m_fileSystemController,
					 downloadFolder       = std::move(downloadFolder),
					 downloadFileName     = std::move(downloadFileName),
					 callback             = std::move(m_callback),
					 installer,
					 startInstaller,
					 silent] {
						if (!startInstaller)
						{
							callback(CheckResult::Downloaded);
						}
						else if (
							installer.type == Util::InstallerType::exe ? logicFactory->StartDetachedProcess(downloadFileName, QStringList {})
							: installer.type == Util::InstallerType::wix
							    ? (silent ? ReinstallMsi(*application, *fileSystemController, *desktopServices, downloadFileName) : desktopServices->OpenUrl(QUrl::fromLocalFile(downloadFolder)))
							    : (assert(false), false)
						)
						{
							callback(CheckResult::Installed);
							return application->AppExit();
						}
						else
						{
							callback(CheckResult::InstallFailed);
						}

						desktopServices->OpenUrl(QUrl::fromLocalFile(downloadFolder));
					}
				);
			},
			[this, progressItem = std::shared_ptr<IProgressController::IProgressItem> {}, bytesReceivedLast = 0LL](const int64_t bytesReceived, const int64_t bytesTotal, bool& stopped) mutable {
				if (!progressItem)
					progressItem = m_progressController->Add(bytesTotal);

				progressItem->Increment(bytesReceived - bytesReceivedLast);
				bytesReceivedLast = bytesReceived;
				if (bytesReceived == bytesTotal)
					progressItem.reset();
				else
					stopped = progressItem->IsStopped();
			}
		);
	}

private:
	std::weak_ptr<const ILogicFactory>                      m_logicFactory;
	std::shared_ptr<const Platform::IPlatformUtilProvider>  m_platformUtilProvider;
	std::shared_ptr<const Util::IApplication>               m_application;
	std::shared_ptr<const Util::IUiFactory>                 m_uiFactory;
	std::shared_ptr<const IDesktopServices>                 m_desktopServices;
	std::shared_ptr<const IFileSystemController>            m_fileSystemController;
	std::shared_ptr<Network::IDownloader>                   m_downloader;
	PropagateConstPtr<ISettings, std::shared_ptr>           m_settings;
	PropagateConstPtr<IProgressController, std::shared_ptr> m_progressController;
	Callback                                                m_callback;
	QObject                                                 m_timerContext;
	Release                                                 m_release;
	QStringList                                             m_nameSplitted;
};

UpdateChecker::UpdateChecker(
	const std::shared_ptr<const ILogicFactory>&            logicFactory,
	std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider,
	std::shared_ptr<const Util::IApplication>              application,
	std::shared_ptr<const Util::IUiFactory>                uiFactory,
	std::shared_ptr<const IDesktopServices>                desktopServices,
	std::shared_ptr<const IFileSystemController>           fileSystemController,
	std::shared_ptr<Network::IDownloader>                  downloader,
	std::shared_ptr<ISettings>                             settings,
	std::shared_ptr<IMainProgressController>               progressController
)
	: m_impl(
		  std::make_shared<Impl>(
			  logicFactory,
			  std::move(platformUtilProvider),
			  std::move(application),
			  std::move(uiFactory),
			  std::move(desktopServices),
			  std::move(fileSystemController),
			  std::move(downloader),
			  std::move(settings),
			  std::move(progressController)
		  )
	  )
{
	PLOGV << "UpdateChecker created";
}

UpdateChecker::~UpdateChecker()
{
	PLOGV << "UpdateChecker destroyed";
}

void UpdateChecker::CheckForUpdate(const bool force, Callback callback)
{
	m_impl->CheckForUpdate(m_impl, force, std::move(callback));
}
