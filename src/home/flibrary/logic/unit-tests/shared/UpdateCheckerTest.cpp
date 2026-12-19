#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "fnd/IsOneOf.h"

#include "interface/logic/IUpdateChecker.h"

#include "gutil/mock/MockUiFactory.h"
#include "logic/di_logic.h"
#include "mock/logic/MockDesktopServices.h"
#include "mock/logic/MockFileSystemController.h"
#include "mock/logic/MockLogicFactory.h"
#include "mock/logic/MockProgressController.h"
#include "mock/network/network/MockDownloader.h"
#include "mock/network/rest/connection/MockConnection.h"
#include "mock/platform/MockPlatformUtil.h"
#include "mock/util/MockApp.h"
#include "mock/util/MockExecutor.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/di.h"
#include "version/AppVersion.h"

#include "config/version.h"

namespace {

using HomeCompa::Util::IApplication;
using HomeCompa::Util::IUiFactory;
using HomeCompa::Util::Test::MockApplication;
using HomeCompa::Util::Test::MockUiFactory;

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Network::Test;
using namespace HomeCompa::Network;
using namespace HomeCompa::Platform::Test;
using namespace HomeCompa::Platform;
using namespace HomeCompa::Test;
using namespace HomeCompa;

constexpr auto REPLY = R"(
{
	"id": 42,
	"name": "#PRODUCT_ID# %1",
	"tag_name": "Release/1/%1",
	"html_url": "html_url.html",
	"body": "",
	"assets": [
		{
			"id": 7,
			"name": "#PRODUCT_ID#-%1-setup-Windows-x86_64.exe",
			"size": 100500,
			"download_count": 1017,
			"browser_download_url": "https://github.com/user/repo/releases/download/Release/1/%1/#PRODUCT_ID#-%1-setup-Windows-x86_64.exe"
		}
	]
})";

struct UpdateCheckerTest : testing::Test
{
#define UPDATE_CHECKER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(MainProgressController)                     \
	X(FileSystemController)                       \
	X(PlatformUtilProvider)                       \
	X(DesktopServices)                            \
	X(LogicFactory)                               \
	X(Application)                                \
	X(Downloader)                                 \
	X(UiFactory)                                  \
	X(Settings)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	UPDATE_CHECKER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		UPDATE_CHECKER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };
#undef READER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO

	Util::InstallerDescription installerDescription;

	std::shared_ptr<IUpdateChecker> updateChecker;

	void SetUp() override
	{
		updateChecker = di.Resolve<IUpdateChecker>();
		ASSERT_TRUE(!!updateChecker);
	}

	void Test(const bool force, QString reply, const IUpdateChecker::CheckResult checkResult) const
	{
		reply.replace("#PRODUCT_ID#", PRODUCT_ID);
		if (force)
		{
			if (IsOneOf(checkResult, IUpdateChecker::CheckResult::Error, IUpdateChecker::CheckResult::Actual, IUpdateChecker::CheckResult::MoreActual))
			{
				EXPECT_CALL(*m_UiFactory, ShowInfo);
			}
		}
		else
		{
			EXPECT_CALL(*m_Settings, Get(QString { "Update/LastCheck" }, testing::Matcher<const QVariant&>(testing::_)))
				.WillOnce(testing::Return(QDateTime::currentDateTime().addDays(-7).toString(Qt::ISODate)));
			EXPECT_CALL(*m_Settings, Set(QString { "Update/LastCheck" }, testing::_, testing::_));
		}

		auto executor = std::make_unique<testing::StrictMock<Util::Test::MockExecutor>>();
		EXPECT_CALL(*executor, DoExecute).WillOnce([](const Util::IExecutor::Task& task, int /*priority*/, bool /*displace*/) {
			Util::IExecutor::ThreadContext ctx;
			task.task(ctx)(0);
			return 0;
		});
		EXPECT_CALL(*m_LogicFactory, GetExecutor).WillOnce(testing::Return(std::move(executor)));

		auto                             connection = std::make_unique<testing::StrictMock<RestAPI::Test::MockConnection>>();
		RestAPI::IConnection::IObserver* observer;
		EXPECT_CALL(*connection, Register).WillOnce([&](auto* o) {
			observer = o;
		});
		EXPECT_CALL(*connection, Unregister);
		EXPECT_CALL(*connection, Get).WillOnce([&](const auto&) {
			const auto doc = QJsonDocument::fromJson(reply.toUtf8());
			observer->HandleReceivedData(doc.object());
		});
		EXPECT_CALL(*m_LogicFactory, CreateRestAPIConnection).WillOnce(testing::Return(std::move(connection)));

		EXPECT_CALL(*m_Application, GetInstallerDescription).Times(testing::AnyNumber()).WillRepeatedly(testing::ReturnRef(installerDescription));

		QEventLoop eventLoop;

		bool called = false;
		EXPECT_NO_THROW(updateChecker->CheckForUpdate(force, [&](const IUpdateChecker::CheckResult result) {
			EXPECT_EQ(result, checkResult);
			called = true;
			eventLoop.exit();
		}));

		eventLoop.exec();

		EXPECT_TRUE(called);
	}

	void DownloadCancelledTest(const QString& message = {}) const
	{
		if (!message.isEmpty())
		{
			EXPECT_CALL(*m_UiFactory, ShowWarning);
		}

		EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::DestructiveRole));
		EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
		EXPECT_CALL(*m_UiFactory, GetExistingDirectory).WillOnce(testing::Return(QString { "folder" }));
		EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("Windows"));

		auto file = std::make_unique<testing::StrictMock<MockIODevice>>();
		EXPECT_CALL(*file, DoOpen).WillOnce(testing::Return(true));
		EXPECT_CALL(*m_FileSystemController, Create).WillOnce(testing::Return(std::move(file)));
		EXPECT_CALL(*m_FileSystemController, Remove);

		auto progressItem = std::make_unique<testing::StrictMock<MockProgressControllerItem>>();
		EXPECT_CALL(*progressItem, Increment);
		EXPECT_CALL(*progressItem, IsStopped).WillOnce(testing::Return(true));

		EXPECT_CALL(*m_MainProgressController, Add).WillOnce(testing::Return(std::move(progressItem)));

		EXPECT_CALL(*m_Downloader, Download).WillOnce([&](const QString&, QIODevice& /*io*/, const IDownloader::OnFinish& callback, const IDownloader::OnProgress& progress, const Headers&) {
			bool stopped = false;
			progress(100500, 2001000, stopped);
			EXPECT_TRUE(stopped);
			callback(42, 5, message);
			return 42;
		});

		auto version = AppVersion::Current();
		++version.patch;
		EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::DownloadCancelled));
	}

	void DownloadTest(const QMessageBox::ButtonRole buttonRole, const IUpdateChecker::CheckResult checkResult) const
	{
		if (buttonRole == QMessageBox::DestructiveRole)
		{
			EXPECT_CALL(*m_UiFactory, GetExistingDirectory).WillOnce(testing::Return(QString { "folder" }));
		}
		else if (buttonRole == QMessageBox::AcceptRole)
		{
			EXPECT_CALL(*m_Application, GetTemporaryDir).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(QString { "temp" }));
		}
		EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(buttonRole));
		EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
		EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("Windows"));

		auto file = std::make_unique<testing::StrictMock<MockIODevice>>();
		EXPECT_CALL(*file, DoOpen).WillOnce(testing::Return(true));
		EXPECT_CALL(*m_FileSystemController, Create).WillOnce(testing::Return(std::move(file)));

		auto progressItem = std::make_unique<testing::StrictMock<MockProgressControllerItem>>();
		EXPECT_CALL(*progressItem, Increment);

		EXPECT_CALL(*m_MainProgressController, Add).WillOnce(testing::Return(std::move(progressItem)));

		EXPECT_CALL(*m_Downloader, Download).WillOnce([&](const QString&, QIODevice& /*io*/, const IDownloader::OnFinish& callback, const IDownloader::OnProgress& progress, const Headers&) {
			bool stopped = false;
			progress(100500, 100500, stopped);
			EXPECT_FALSE(stopped);
			callback(42, 0, {});
			return 42;
		});

		auto version = AppVersion::Current();
		++version.patch;
		EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), checkResult));
	}
};

TEST_F(UpdateCheckerTest, JustChecked)
{
	EXPECT_CALL(*m_Settings, Get(QString { "Update/LastCheck" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QDateTime::currentDateTime().addSecs(-60).toString(Qt::ISODate)));

	bool called = false;
	EXPECT_NO_THROW(updateChecker->CheckForUpdate(false, [&](const IUpdateChecker::CheckResult result) {
		EXPECT_EQ(result, IUpdateChecker::CheckResult::TooEarly);
		called = true;
	}));
	EXPECT_TRUE(called);
}

TEST_F(UpdateCheckerTest, BadReply)
{
	EXPECT_NO_THROW(Test(false, "{}", IUpdateChecker::CheckResult::Error));
}

TEST_F(UpdateCheckerTest, BadReplyForce)
{
	EXPECT_NO_THROW(Test(true, "{}", IUpdateChecker::CheckResult::Error));
}

TEST_F(UpdateCheckerTest, ErrorReply)
{
	EXPECT_NO_THROW(Test(true, R"()", IUpdateChecker::CheckResult::Error));
}

TEST_F(UpdateCheckerTest, BadVersionNumber)
{
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(AppVersion::Current().ToString(2)), IUpdateChecker::CheckResult::Error));
}

TEST_F(UpdateCheckerTest, Discarded)
{
	EXPECT_CALL(*m_Settings, Get(QString { "Update/SkippedVersion" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(42));
	EXPECT_NO_THROW(Test(false, QString(REPLY).arg(AppVersion::Current().ToString(3)), IUpdateChecker::CheckResult::Discarded));
}

TEST_F(UpdateCheckerTest, Actual)
{
	EXPECT_CALL(*m_Settings, Get(QString { "Update/SkippedVersion" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_NO_THROW(Test(false, QString(REPLY).arg(AppVersion::Current().ToString(3)), IUpdateChecker::CheckResult::Actual));
}

TEST_F(UpdateCheckerTest, ActualForse)
{
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(AppVersion::Current().ToString(3)), IUpdateChecker::CheckResult::Actual));
}

TEST_F(UpdateCheckerTest, MoreActual)
{
	auto version = AppVersion::Current();
	--version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::MoreActual));
}

TEST_F(UpdateCheckerTest, Skipped)
{
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::RejectRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	auto version = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::Skipped));
}

TEST_F(UpdateCheckerTest, Discard)
{
	EXPECT_CALL(*m_Settings, Set(QString { "Update/SkippedVersion" }, testing::_, testing::_));
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::ActionRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	auto version = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::Skipped));
}

TEST_F(UpdateCheckerTest, UnsupportedPlatform)
{
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::DestructiveRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	EXPECT_CALL(*m_UiFactory, ShowWarning).WillOnce(testing::Return(QMessageBox::No));
	EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("UnexpectedFakePlatform"));
	auto version = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::NotFound));
}

TEST_F(UpdateCheckerTest, UnsupportedExt)
{
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::DestructiveRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	EXPECT_CALL(*m_UiFactory, ShowWarning).WillOnce(testing::Return(QMessageBox::No));
	EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("Windows"));
	installerDescription.ext = "docx";
	auto version             = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::NotFound));
}

TEST_F(UpdateCheckerTest, UnsupportedPlatformGoToSite)
{
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::DestructiveRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	EXPECT_CALL(*m_UiFactory, ShowWarning).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("UnexpectedFakePlatform"));
	EXPECT_CALL(*m_DesktopServices, OpenUrl);
	auto version = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::NotFound));
}

TEST_F(UpdateCheckerTest, DownloadDiscardSave)
{
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::DestructiveRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	EXPECT_CALL(*m_UiFactory, GetExistingDirectory).WillOnce(testing::Return(QString {}));
	EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("Windows"));
	auto version = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::NotSaved));
}

TEST_F(UpdateCheckerTest, DownloadCannotSave)
{
	EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(QMessageBox::DestructiveRole));
	EXPECT_CALL(*m_UiFactory, GetParentWidgetFontSize).WillOnce(testing::Return(10));
	EXPECT_CALL(*m_UiFactory, GetExistingDirectory).WillOnce(testing::Return(QString { "folder" }));
	EXPECT_CALL(*m_UiFactory, ShowError);
	EXPECT_CALL(*m_PlatformUtilProvider, GetPlatformName).WillOnce(testing::Return("Windows"));

	auto file = std::make_unique<testing::StrictMock<MockIODevice>>();
	EXPECT_CALL(*file, DoOpen).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_FileSystemController, Create).WillOnce(testing::Return(std::move(file)));

	auto version = AppVersion::Current();
	++version.patch;
	EXPECT_NO_THROW(Test(true, QString(REPLY).arg(version.ToString(3)), IUpdateChecker::CheckResult::CannotSave));
}

TEST_F(UpdateCheckerTest, DownloadCancelled)
{
	DownloadCancelledTest();
}

TEST_F(UpdateCheckerTest, DownloadCancelledMessage)
{
	DownloadCancelledTest("Download cancelled");
}

TEST_F(UpdateCheckerTest, JustDownloaded)
{
	installerDescription.installable = false;
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));
	EXPECT_CALL(*m_DesktopServices, OpenUrl);
	DownloadTest(QMessageBox::DestructiveRole, IUpdateChecker::CheckResult::Downloaded);
}

TEST_F(UpdateCheckerTest, InstallExeFailed)
{
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_DesktopServices, OpenUrl);
	EXPECT_CALL(*m_LogicFactory, StartDetachedProcess).WillOnce(testing::Return(false));
	DownloadTest(QMessageBox::DestructiveRole, IUpdateChecker::CheckResult::InstallFailed);
}

TEST_F(UpdateCheckerTest, ExeInstalled)
{
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_LogicFactory, StartDetachedProcess).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_Application, AppExit);
	DownloadTest(QMessageBox::DestructiveRole, IUpdateChecker::CheckResult::Installed);
}

TEST_F(UpdateCheckerTest, InstallWixFailed)
{
	installerDescription.type = Util::InstallerType::wix;
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	DownloadTest(QMessageBox::DestructiveRole, IUpdateChecker::CheckResult::InstallFailed);
}

TEST_F(UpdateCheckerTest, WixInstalled)
{
	installerDescription.type = Util::InstallerType::wix;
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_Application, AppExit);
	DownloadTest(QMessageBox::DestructiveRole, IUpdateChecker::CheckResult::Installed);
}

TEST_F(UpdateCheckerTest, InstallWixSilentBatchWriteError)
{
	installerDescription.type = Util::InstallerType::wix;
	EXPECT_CALL(*m_Application, AppFilePath).WillOnce(testing::Return("app_file_path"));
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(0));
	DownloadTest(QMessageBox::AcceptRole, IUpdateChecker::CheckResult::InstallFailed);
}

TEST_F(UpdateCheckerTest, InstallWixSilentBatchStartError)
{
	installerDescription.type = Util::InstallerType::wix;
	EXPECT_CALL(*m_Application, AppFilePath).WillOnce(testing::Return("app_file_path"));
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce([](const QString&, const QByteArray& bytes) {
		return bytes.size();
	});
	DownloadTest(QMessageBox::AcceptRole, IUpdateChecker::CheckResult::InstallFailed);
}

} // namespace
