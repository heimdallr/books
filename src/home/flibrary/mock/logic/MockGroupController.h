#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IGroupController.h"

namespace HomeCompa::Flibrary::Test {

class MockGroupController : public IGroupController
{
public: // IGroupController
	MOCK_METHOD(void, CreateNew, (Callback callback), (const, override));
	MOCK_METHOD(void, Rename, (Id id, QString name, Callback callback), (const, override));
	MOCK_METHOD(void, Remove, (Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, AddToGroup, (Id id, Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, MoveToGroup, (Id id, Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, RemoveFromGroup, (Id id, Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, RemoveBooks, (Id id, Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, RemoveAuthors, (Id id, Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, RemoveSeries, (Id id, Ids ids, Callback callback), (const, override));
	MOCK_METHOD(void, RemoveKeywords, (Id id, Ids ids, Callback callback), (const, override));
};

static_assert(!std::is_abstract_v<MockGroupController>, "MockGroupController is abstract!");

} // namespace HomeCompa::Flibrary::Test
