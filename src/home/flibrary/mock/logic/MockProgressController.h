#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IProgressController.h"

namespace HomeCompa::Flibrary::Test {

class MockProgressControllerObserver : public IProgressController::IObserver
{
public: // IProgressController::IObserver
	MOCK_METHOD(void, OnStartedChanged, (), (override));
	MOCK_METHOD(void, OnValueChanged, (), (override));
	MOCK_METHOD(void, OnStop, (), (override));
};

class MockProgressControllerItem : public IProgressController::IProgressItem
{
public: // IProgressController::IProgressItem
	MOCK_METHOD(void, Increment, (int64_t value), (override));
	MOCK_METHOD(bool, IsStopped, (), (const, noexcept, override));
};

class MockProgressController : public IProgressController
{
public: // IProgressController
	MOCK_METHOD(bool, IsStarted, (), (const, noexcept, override));
	MOCK_METHOD(std::unique_ptr<IProgressItem>, Add, (int64_t value), (override));
	MOCK_METHOD(double, GetValue, (), (const, noexcept, override));
	MOCK_METHOD(void, Stop, (), (override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

class MockMainProgressController : public IMainProgressController
{
public: // IMainProgressController
	MOCK_METHOD(bool, IsStarted, (), (const, noexcept, override));
	MOCK_METHOD(std::unique_ptr<IProgressItem>, Add, (int64_t value), (override));
	MOCK_METHOD(double, GetValue, (), (const, noexcept, override));
	MOCK_METHOD(void, Stop, (), (override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

static_assert(!std::is_abstract_v<MockProgressControllerObserver>, "MockProgressControllerObserver is abstract!");
static_assert(!std::is_abstract_v<MockProgressControllerItem>, "MockProgressControllerItem is abstract!");
static_assert(!std::is_abstract_v<MockProgressController>, "MockProgressController is abstract!");
static_assert(!std::is_abstract_v<MockMainProgressController>, "MockMainProgressController is abstract!");

} // namespace HomeCompa::Flibrary::Test
