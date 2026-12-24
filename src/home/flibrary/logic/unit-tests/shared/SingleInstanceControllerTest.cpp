#include <thread>

#include <QApplication>
#include <QElapsedTimer>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "fnd/ScopedCall.h"

#include "interface/constants/SettingsConstant.h"
#include "interface/logic/ISingleInstanceController.h"

#include "logic/di_logic.h"
#include "mock/logic/MockSingleInstanceController.h"
#include "mock/ui/MockUiFactory.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

constexpr auto SERVER_NAME = "dd51de1b-7ef5-426b-baf0-180c20a6310e";

class Process
{
	NON_COPY_MOVABLE(Process)

public:
	Process()
	{
		[this] {
			m_process.setWorkingDirectory(QCoreApplication::applicationDirPath());
			m_process.setProcessChannelMode(QProcess::ForwardedChannels);
			const auto appPath = QCoreApplication::applicationDirPath() + "/ut_test_app";

			QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
#ifdef Q_OS_LINUX
			env.insert("LD_LIBRARY_PATH", QCoreApplication::applicationDirPath());
#elif defined(Q_OS_DARWIN)
			env.insert("DYLD_LIBRARY_PATH", QCoreApplication::applicationDirPath());
#endif
			m_process.setProcessEnvironment(env);
			m_process.start(appPath, QStringList {});

			ASSERT_TRUE(m_process.waitForStarted()) << "Error code: " << m_process.error() << " | Message: " << m_process.errorString().toStdString() << " | Path: " << appPath.toStdString();
		}();
	}

	~Process()
	{
		m_process.terminate();
		if (!m_process.waitForFinished(3000))
		{
			m_process.kill();
			m_process.waitForFinished(1000);
		}
	}

	QProcess& GetProcess() noexcept
	{
		return m_process;
	}

private:
	QProcess m_process;
};

auto StartTestApp(const bool startApp)
{
	std::unique_ptr<Process> result;

	if (!startApp)
		return result;

	result = std::make_unique<Process>();

	auto& process = *result;

	QLocalSocket  socket;
	QElapsedTimer timer;
	timer.start();
	bool connected = false;

	[&] {
		while (timer.elapsed() < 5000)
		{
			ASSERT_EQ(process.GetProcess().state(), QProcess::Running) << "test app stopped";

			socket.connectToServer(SERVER_NAME);
			if (socket.waitForConnected(100))
			{
				connected = true;
				break;
			}

			socket.abort();
			std::this_thread::sleep_for(std::chrono::milliseconds(50));
		}

		ASSERT_TRUE(connected) << "Cannot connect to test app: " << socket.errorString().toStdString();
		socket.disconnectFromServer();
		if (socket.state() != QLocalSocket::UnconnectedState)
			socket.waitForDisconnected(1000);
	}();

	return result;
}

struct SingleInstanceControllerTest : testing::Test
{
#define SINGLE_INSTANCE_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(UiFactory)                                              \
	X(Settings)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	SINGLE_INSTANCE_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		SINGLE_INSTANCE_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef SINGLE_INSTANCE_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO

	void SetUp() override
	{
		QLocalServer::removeServer(SERVER_NAME);
	}

	void TearDown() override
	{
		QLocalServer::removeServer(SERVER_NAME);
	}

	void Test(const bool hideToTray, const QString& mode, const bool startApp = true) const
	{
		[[maybe_unused]] const auto contest = StartTestApp(startApp);

		EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::PREFER_HIDE_TO_TRAY_KEY }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(hideToTray));
		EXPECT_CALL(*m_Settings, Get(QString { "Preferences/MultipleInstance" }, testing::Matcher<const QVariant&>(testing::_))).Times(testing::AnyNumber()).WillOnce(testing::Return(mode));
		const auto                           controller = di.Resolve<ISingleInstanceController>();
		MockSingleInstanceControllerObserver observer;
		controller->RegisterObserver(&observer);
		EXPECT_EQ(controller->IsFirstSingleInstanceApp(), !startApp);
		controller->UnregisterObserver(&observer);
	}
};

TEST_F(SingleInstanceControllerTest, Observer)
{
	QEventLoop eventLoop;
	EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::PREFER_HIDE_TO_TRAY_KEY }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(true));
	const auto                                                controller = di.Resolve<ISingleInstanceController>();
	testing::StrictMock<MockSingleInstanceControllerObserver> observer;
	EXPECT_CALL(observer, OnStartAnotherApp).WillOnce([&] {
		eventLoop.exit();
	});
	controller->RegisterObserver(&observer);

	const Process process;

	eventLoop.exec();
}

TEST_F(SingleInstanceControllerTest, Single)
{
	EXPECT_NO_THROW(Test(true, "Disabled", false));
}

TEST_F(SingleInstanceControllerTest, Enable)
{
	EXPECT_NO_THROW(Test(false, "Enabled"));
}

TEST_F(SingleInstanceControllerTest, HideToTray)
{
	EXPECT_ANY_THROW(Test(true, "Enabled"));
}

TEST_F(SingleInstanceControllerTest, Disabled)
{
	EXPECT_ANY_THROW(Test(false, "Disabled"));
}

TEST_F(SingleInstanceControllerTest, DialogYes)
{
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_NO_THROW(Test(false, "Dialog"));
}

TEST_F(SingleInstanceControllerTest, DialogNo)
{
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));
	EXPECT_ANY_THROW(Test(false, "Dialog"));
}

TEST_F(SingleInstanceControllerTest, DialogCancel)
{
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Cancel));
	EXPECT_ANY_THROW(Test(false, "Dialog"));
}

} // namespace
