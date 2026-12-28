#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IBooksExtractor.h"

namespace HomeCompa::Flibrary::Test {

class MockBooksExtractor : public IBooksExtractor
{
public: // IBooksExtractor
	MOCK_METHOD(void, ExtractAsArchives, (QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback), (override));
	MOCK_METHOD(void, ExtractAsIs, (QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback), (override));
	MOCK_METHOD(void, ExtractUnpack, (QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback), (override));
	MOCK_METHOD(void, ExtractAsScript, (QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback), (override));
};

static_assert(!std::is_abstract_v<MockBooksExtractor>, "MockBooksExtractor is abstract!");

} // namespace HomeCompa::Flibrary::Test
