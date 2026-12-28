#include <gtest/gtest.h>

#include "interface/logic/ITaskQueue.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct TaskQueueTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	std::shared_ptr<ITaskQueue> taskQueue;

	void SetUp() override
	{
		taskQueue = di.Resolve<ITaskQueue>();
		ASSERT_TRUE(!!taskQueue);
	}
};

TEST_F(TaskQueueTest, Stub)
{
	EXPECT_NO_THROW(taskQueue->Execute());
}

TEST_F(TaskQueueTest, Task)
{
	bool called = false;
	EXPECT_NO_THROW(taskQueue->Enqueue([&] {
		called = true;
		return true;
	}));
	EXPECT_FALSE(called);
	EXPECT_NO_THROW(taskQueue->Execute());
	EXPECT_TRUE(called);

	called = false;
	EXPECT_NO_THROW(taskQueue->Execute());
	EXPECT_FALSE(called);
}

TEST_F(TaskQueueTest, Tasks)
{
	int callCount = 0;
	EXPECT_NO_THROW(taskQueue->Enqueue([&] {
		++callCount;
		return true;
	}));
	EXPECT_NO_THROW(taskQueue->Enqueue([&] {
		++callCount;
		return true;
	}));
	EXPECT_NO_THROW(taskQueue->Enqueue([&] {
		++callCount;
		return true;
	}));
	EXPECT_EQ(callCount, 0);

	EXPECT_NO_THROW(taskQueue->Execute());
	EXPECT_EQ(callCount, 3);

	EXPECT_NO_THROW(taskQueue->Execute());
	EXPECT_EQ(callCount, 3);
}

TEST_F(TaskQueueTest, TaskFailed)
{
	bool called = false;
	EXPECT_NO_THROW(taskQueue->Enqueue([&] {
		called = true;
		return false;
	}));

	EXPECT_NO_THROW(taskQueue->Execute());
	EXPECT_TRUE(called);

	called = false;
	EXPECT_NO_THROW(taskQueue->Execute());
	EXPECT_TRUE(called);
}

} // namespace
