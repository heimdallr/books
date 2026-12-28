#include <QCoreApplication>

#include <gtest/gtest.h>

#include "util/xml/Initializer.h"

int main(int argc, char* argv[])
{
#ifdef Q_OS_LINUX
	qputenv("QT_QPA_PLATFORM", "offscreen");
#endif

	QCoreApplication                        app(argc, argv);
	HomeCompa::Util::XMLPlatformInitializer xmlPlatformInitializer;

	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
