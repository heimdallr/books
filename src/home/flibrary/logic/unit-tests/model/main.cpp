#include <QCoreApplication>

#include <gtest/gtest.h>

#include "logging/init.h"

using namespace HomeCompa;

int main(int argc, char* argv[])
{
#ifdef Q_OS_LINUX
	qputenv("QT_QPA_PLATFORM", "offscreen");
#endif

	QCoreApplication        app(argc, argv);
	Log::LoggingInitializer logging(Log::LoggingInitializer::STUB);

	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
