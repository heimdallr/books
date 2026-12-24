#include <QCoreApplication>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/IProgressController.h"

#include "logic/di_logic.h"
#include "mock/logic/MockProgressController.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct ProgressControllerTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	std::shared_ptr<IProgressController>                                controller;
	testing::StrictMock<Flibrary::Test::MockProgressControllerObserver> observer;

	void SetUp() override
	{
		controller = di.Resolve<IProgressController>();
		ASSERT_TRUE(!!controller);
		controller->RegisterObserver(&observer);
	}

	void TearDown() override
	{
		controller->UnregisterObserver(&observer);
	}
};

TEST_F(ProgressControllerTest, Stub)
{
	EXPECT_FALSE(controller->IsStarted());
}

TEST_F(ProgressControllerTest, Test)
{
	EXPECT_CALL(observer, OnStartedChanged).Times(2);

	auto item1 = controller->Add(120);
	QCoreApplication::processEvents();
	auto item2 = controller->Add(120);
	QCoreApplication::processEvents();

	EXPECT_TRUE(controller->IsStarted());

	EXPECT_DOUBLE_EQ(controller->GetValue(), 0.0);

	EXPECT_CALL(observer, OnValueChanged).Times(7);
	for (int i = 0; i < 8; ++i)
		item1->Increment(20);
	item1.reset();
	QCoreApplication::processEvents();

	EXPECT_DOUBLE_EQ(controller->GetValue(), 0.5);

	EXPECT_CALL(observer, OnValueChanged).Times(5);
	for (int i = 0; i < 6; ++i)
	{
		item2->Increment(30);
		QCoreApplication::processEvents();
	}
	item2.reset();
	QCoreApplication::processEvents();

	EXPECT_DOUBLE_EQ(controller->GetValue(), 1.0);
	QCoreApplication::processEvents();
	EXPECT_FALSE(controller->IsStarted());
}

TEST_F(ProgressControllerTest, Stop)
{
	EXPECT_CALL(observer, OnStartedChanged).Times(2);

	auto item1 = controller->Add(120);
	QCoreApplication::processEvents();
	auto item2 = controller->Add(120);
	QCoreApplication::processEvents();

	EXPECT_CALL(observer, OnValueChanged).Times(3);
	for (int i = 0; i < 3; ++i)
		item1->Increment(20);
	QCoreApplication::processEvents();

	EXPECT_CALL(observer, OnStop).WillOnce([&]() {
		item2.reset();
		item1.reset();
	});
	controller->Stop();
	QCoreApplication::processEvents();

	EXPECT_FALSE(controller->IsStarted());
}

} // namespace
