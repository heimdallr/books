#pragma once

#include <gmock/gmock.h>

#include "interface/logic/INavigationUndoRedo.h"

namespace HomeCompa::Flibrary::Test {

class MockNavigationUndoRedoObserver : public INavigationUndoRedo::IObserver
{
public: // INavigationUndoRedo::IObserver
	MOCK_METHOD(void, OnStateChanged, (), (override));
	MOCK_METHOD(void, OnApply, (NavigationMode navigationMode, const QString& navigationId, long long bookId), (override));
};

class MockNavigationUndoRedo : public INavigationUndoRedo
{
public: // INavigationUndoRedo
	MOCK_METHOD(void, Undo, (), (override));
	MOCK_METHOD(void, Redo, (), (override));
	MOCK_METHOD(bool, IsUndoAvailable, (), (const, noexcept, override));
	MOCK_METHOD(bool, IsRedoAvailable, (), (const, noexcept, override));
	MOCK_METHOD(void, SetCurrentNavigation, (NavigationMode navigationMode, QString navigationId), (override));
	MOCK_METHOD(void, SetCurrentBook, (long long bookId), (override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

static_assert(!std::is_abstract_v<MockNavigationUndoRedoObserver>, "MockNavigationUndoRedoObserver is abstract!");
static_assert(!std::is_abstract_v<MockNavigationUndoRedo>, "MockNavigationUndoRedo is abstract!");

} // namespace HomeCompa::Flibrary::Test
