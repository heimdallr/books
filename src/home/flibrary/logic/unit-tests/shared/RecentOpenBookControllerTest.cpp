#include <QEventLoop>
#include <QMenu>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/IRecentOpenBookController.h"

#include "logic/di_logic.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseController.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/ui/MockUiFactory.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct RecentOpenBookControllerTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
	X(CollectionProvider)     \
	X(DatabaseController)     \
	X(DatabaseProvider)       \
	X(UiFactory)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };
};

TEST_F(RecentOpenBookControllerTest, Stub)
{
	EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).WillOnce(testing::Return(false));
	const auto controller = di.Resolve<IRecentOpenBookController>();
	ASSERT_TRUE(!!controller);
}

TEST_F(RecentOpenBookControllerTest, Create)
{
	QMenu      menu;
	QEventLoop eventLoop;

	int callCount = 0;
	EXPECT_CALL(*m_UiFactory, UpdateRecentOpenBookControllerMenu).Times(testing::AnyNumber()).WillRepeatedly([&](QMenu&) {
		++callCount;
		eventLoop.exit();
	});
	EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_DatabaseController, DoRegisterObserver);
	const auto controller = di.Resolve<IRecentOpenBookController>();
	controller->SetMenu(&menu);
	ASSERT_TRUE(!!controller);
	eventLoop.exec();

	m_DatabaseController->Perform(&IDatabaseProvider::IObserver::OnInsert, "", "FakeTableName", 1);
	m_DatabaseController->Perform(&IDatabaseProvider::IObserver::OnUpdate, "", "Export_List_User", 1);

	m_DatabaseController->Perform(&IDatabaseProvider::IObserver::OnInsert, "", "Export_List_User", 1);
	eventLoop.exec();

	m_DatabaseController->Perform(&IDatabaseProvider::IObserver::OnDelete, "", "Export_List_User", 1);
	eventLoop.exec();

	EXPECT_EQ(callCount, 3);
}

} // namespace
