#pragma once

#include <gmock/gmock.h>

#include "interface/logic/ITaskQueue.h"

namespace HomeCompa::Flibrary::Test {

class MockTaskQueue : public ITaskQueue
{
public: // ITaskQueue
	MOCK_METHOD(void, Enqueue, (Task task), (override));
	MOCK_METHOD(void, Execute, (), (override));
};

static_assert(!std::is_abstract_v<MockTaskQueue>, "MockTaskQueue is abstract!");

} // namespace HomeCompa::Flibrary::Test
