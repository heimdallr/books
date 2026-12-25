#include <QCoreApplication>

#include <gtest/gtest.h>

#include "interface/logic/ICommandLine.h"

#include "logic/di_logic.h"
#include "mock/util/MockApp.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Util::Test;
using namespace HomeCompa::Util;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct CommandLineTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
	X(Application)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef MOCK_ITEMS_X_MACRO
};

TEST_F(CommandLineTest, NoCommandLineParameters)
{
	EXPECT_CALL(*m_Application, GetCommandLine).WillOnce(testing::Return(QCoreApplication::arguments()));
	const auto commandLine = di.Resolve<ICommandLine>();
	ASSERT_TRUE(!!commandLine);
	EXPECT_TRUE(commandLine->GetInpxDir().empty());
}

TEST_F(CommandLineTest, NoInpxParameterFound)
{
	EXPECT_CALL(*m_Application, GetCommandLine).WillOnce(testing::Return(QCoreApplication::arguments() << "fake_argument"));
	const auto commandLine = di.Resolve<ICommandLine>();
	ASSERT_TRUE(!!commandLine);
	EXPECT_TRUE(commandLine->GetInpxDir().empty());
}

TEST_F(CommandLineTest, InpxParameterFound)
{
	EXPECT_CALL(*m_Application, GetCommandLine).WillOnce(testing::Return(QCoreApplication::arguments() << "folder/file.inpx"));
	const auto commandLine = di.Resolve<ICommandLine>();
	ASSERT_TRUE(!!commandLine);
	EXPECT_EQ(commandLine->GetInpxDir(), "folder");
}

} // namespace
