#include <QCoreApplication>
#include <QTimer>

#include "interface/constants/SettingsConstant.h"
#include "interface/logic/ISingleInstanceController.h"

#include "Hypodermic/Hypodermic.h"
#include "logic/di_logic.h"
#include "mock/ui/MockUiFactory.h"
#include "mock/util/MockSettings.h"

using namespace HomeCompa;

int main(int argc, char* argv[])
{
#ifdef Q_OS_LINUX
	qputenv("QT_QPA_PLATFORM", "offscreen");
#endif

	const auto uiFactory = std::make_shared<testing::NiceMock<Flibrary::Test::MockUiFactory>>();
	const auto settings  = std::make_shared<testing::NiceMock<Test::MockSettings>>();
	ON_CALL(*settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillByDefault([](const QString& key, const QVariant& defaultValue) {
		return key == Flibrary::Constant::Settings::PREFER_HIDE_TO_TRAY_KEY ? QVariant { true } : defaultValue;
	});

	std::shared_ptr<Hypodermic::Container> container;
	{
		Hypodermic::ContainerBuilder builder;
		Flibrary::DiLogic(builder, container);
		builder.registerInstance(settings).as<ISettings>();
		builder.registerInstance(uiFactory).as<Flibrary::IUiFactory>();
		container = builder.build();
	}

	QCoreApplication app(argc, argv);

	try
	{
		[[maybe_unused]] const auto si = container->resolve<Flibrary::ISingleInstanceController>();
		QTimer::singleShot(60000, &app, [] {
			QCoreApplication::exit();
		});
		return QCoreApplication::exec();
	}
	catch (const std::exception&)
	{
	}
	catch (...)
	{
	}
	return 1;
}
