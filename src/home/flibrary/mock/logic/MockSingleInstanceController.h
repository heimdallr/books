#pragma once

#include <gmock/gmock.h>

#include "interface/logic/ISingleInstanceController.h"

namespace HomeCompa::Flibrary::Test {

class MockSingleInstanceControllerObserver : public ISingleInstanceController::IObserver
{
public: // ISingleInstanceController::IObserver
	MOCK_METHOD(void, OnStartAnotherApp, (), (override));
};

class MockSingleInstanceController : public ISingleInstanceController
{
public: // ISingleInstanceController
	MOCK_METHOD(bool, IsFirstSingleInstanceApp, (), (const, override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

static_assert(!std::is_abstract_v<MockSingleInstanceControllerObserver>, "MockSingleInstanceControllerObserver is abstract!");
static_assert(!std::is_abstract_v<MockSingleInstanceController>, "MockSingleInstanceController is abstract!");

}
