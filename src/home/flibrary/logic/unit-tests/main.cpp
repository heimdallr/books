#include <QApplication>

#include <gtest/gtest.h>

#include "util/xml/Initializer.h"

int main(int argc, char* argv[])
{
#ifdef Q_OS_LINUX
	qputenv("QT_QPA_PLATFORM", "offscreen");
#endif

	QApplication                            app(argc, argv);
	HomeCompa::Util::XMLPlatformInitializer xmlPlatformInitializer;

	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}

namespace {

TEST(Logic, Main)
{
	SUCCEED();
}

}
