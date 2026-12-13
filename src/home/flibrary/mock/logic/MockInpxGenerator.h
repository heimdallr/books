#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IInpxGenerator.h"

namespace HomeCompa::Flibrary::Test {

class MockInpxGenerator : public IInpxGenerator
{
public: // IInpxGenerator
	MOCK_METHOD(void, ExtractAsInpxCollection, (QString inpxFileName, const std::vector<QString>& idList, const class IBookInfoProvider& dataProvider, Callback callback), (override));
	MOCK_METHOD(void, GenerateInpx, (QString inpxFileName, const std::vector<QString>& idList, const IBookInfoProvider& dataProvider, Callback callback), (override));
	MOCK_METHOD(void, GenerateInpx, (QString inpxFileName, Callback callback), (override));
};

static_assert(!std::is_abstract_v<MockInpxGenerator>, "MockInpxGenerator is abstract!");

} // namespace HomeCompa::Flibrary::Test
