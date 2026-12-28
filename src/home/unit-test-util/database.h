#pragma once

#include <concepts>
#include <memory>

#include <QString>

#include "export/unit-test-util.h"

namespace HomeCompa::DB {

class IDatabase;
class IDatabaseWritable;

}

namespace HomeCompa::Test {

namespace Details {

template <typename T, typename... AllowedTypes>
concept IsOneOf = (... || std::same_as<T, AllowedTypes>);

template <typename T>
concept ExportedDatabaseType = IsOneOf<T, DB::IDatabase, DB::IDatabaseWritable>;

}

struct CollectionContent
{
	long long bookId;
	long long authorId;
	long long seriesId;
	QString   genreCode;
	long long keywordId;

	QString bookTitle;
	QString authorTitle;
	QString seriesTitle;
	QString genreTitle;
	QString keywordTitle;
	QString language;
};

UNIT_TEST_UTIL_EXPORT CollectionContent GetCollectionContent(DB::IDatabase& db);

template <Details::ExportedDatabaseType T>
UNIT_TEST_UTIL_EXPORT std::unique_ptr<T> CreateDatabase();

extern template UNIT_TEST_UTIL_EXPORT std::unique_ptr<DB::IDatabase> CreateDatabase();
extern template UNIT_TEST_UTIL_EXPORT std::unique_ptr<DB::IDatabaseWritable> CreateDatabase();

} // namespace HomeCompa::Test
