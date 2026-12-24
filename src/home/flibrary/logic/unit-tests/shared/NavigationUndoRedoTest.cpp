#include <QEventLoop>
#include <QTimer>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/INavigationUndoRedo.h"
#include "mock/logic/MockNavigationUndoRedo.h"
#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct NavigationUndoRedoTest : testing::Test
{
#define NAVIGATION_UNDO_REDO_TEST_MOCK_ITEMS_X_MACRO(X)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	NAVIGATION_UNDO_REDO_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		NAVIGATION_UNDO_REDO_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef NAVIGATION_UNDO_REDO_TEST_MOCK_ITEMS_X_MACRO

	testing::StrictMock<MockNavigationUndoRedoObserver> observer;
	std::shared_ptr<INavigationUndoRedo> controller;

	void SetUp() override
	{
		controller = di.Resolve<INavigationUndoRedo>();
		ASSERT_TRUE(!!controller);
		controller->RegisterObserver(&observer);
	}

	void TearDown() override
	{
		controller->UnregisterObserver(&observer);
	}
};

TEST_F(NavigationUndoRedoTest, Init)
{
	EXPECT_FALSE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());
}

TEST_F(NavigationUndoRedoTest, UndoRedo)
{
	QEventLoop eventLoop;

	EXPECT_CALL(observer, OnStateChanged).Times(testing::AnyNumber()).WillRepeatedly([&]() {
		eventLoop.exit();
	});

	controller->SetCurrentNavigation(NavigationMode::Groups, "1");
	controller->SetCurrentBook(42);
	eventLoop.exec();
	EXPECT_FALSE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());

	controller->SetCurrentBook(100500);
	eventLoop.exec();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());

	controller->SetCurrentBook(43123);
	eventLoop.exec();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());

	EXPECT_CALL(observer, OnApply(NavigationMode::Groups, QString { "1" }, 100500));
	controller->Undo();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_TRUE(controller->IsRedoAvailable());

	EXPECT_CALL(observer, OnApply(NavigationMode::Groups, QString { "1" }, 43123));
	controller->Redo();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());

	EXPECT_CALL(observer, OnApply(NavigationMode::Groups, QString { "1" }, 100500));
	controller->Undo();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_TRUE(controller->IsRedoAvailable());

	EXPECT_CALL(observer, OnApply(NavigationMode::Groups, QString { "1" }, 42));
	controller->Undo();
	EXPECT_FALSE(controller->IsUndoAvailable());
	EXPECT_TRUE(controller->IsRedoAvailable());

	controller->SetCurrentBook(36);
	eventLoop.exec();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());

	QTimer::singleShot(500, [&] {
		eventLoop.exit();
	});
	controller->SetCurrentBook(36);
	eventLoop.exec();
	EXPECT_TRUE(controller->IsUndoAvailable());
	EXPECT_FALSE(controller->IsRedoAvailable());
}

} // namespace
