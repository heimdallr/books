#include <QEventLoop>
#include <QTemporaryDir>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/IDataProvider.h"

#include "logic/data/BooksTreeGenerator.h"
#include "logic/di_logic.h"
#include "mock/logic/MockAuthorAnnotationController.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDataProvider.h"
#include "mock/logic/MockDatabaseController.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockFilterProvider.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

#include "Constant.h"
#include "zip.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;
using namespace HomeCompa;

#define DATA_PROVIDER_TEST_MOCK_ITEMS_X_MACRO             \
DATA_PROVIDER_TEST_MOCK_ITEM(Settings)                    \
DATA_PROVIDER_TEST_MOCK_ITEM(CollectionProvider)          \
DATA_PROVIDER_TEST_MOCK_ITEM(DatabaseController)          \
DATA_PROVIDER_TEST_MOCK_ITEM(DatabaseProvider)            \
DATA_PROVIDER_TEST_MOCK_ITEM(FilterProvider)              \
DATA_PROVIDER_TEST_MOCK_ITEM(AuthorAnnotationController)

struct DataProviderTest : testing::Test
{
	std::unique_ptr<QTemporaryDir> temporaryDir;
	CollectionTest                 collection;
	std::unique_ptr<DB::IDatabase> database { CreateDatabase<DB::IDatabase>() };

	long long bookId = -1, authorId = -1, seriesId = -1, keywordId = -1;
	QString   genreCode;
	QString   bookFileName, bookFolderTitle;

#define DATA_PROVIDER_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	DATA_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
#undef DATA_PROVIDER_TEST_MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, auto& container) {
		DiLogic(builder, container);
#define DATA_PROVIDER_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		DATA_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
#undef DATA_PROVIDER_TEST_MOCK_ITEM
	} };

	void SetUp() override
	{
		EXPECT_CALL(*m_DatabaseController, DoRegisterObserver);

		const auto query = database->CreateQuery(R"(
select b.BookID, a.AuthorID, s.SeriesID, g.GenreCode, k.KeywordID, b.FileName||b.Ext, f.FolderTitle
from Books b
join Folders f on f.FolderID = b.FolderID
left join Author_List a on a.BookID = b.BookID
left join Series_List s on s.BookID = b.BookID
left join Genre_List g on g.BookID = b.BookID
left join Keyword_List k on k.BookID = b.BookID
)");
		ASSERT_TRUE(query->Execute());
		ASSERT_FALSE(query->Eof());
		std::tie(bookId, authorId, seriesId, genreCode, keywordId, bookFileName, bookFolderTitle) = query->Get<long long, long long, long long, QString, long long, QString, QString>();
	}

	void SetupActiveCollection()
	{
		EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).Times(testing::AnyNumber()).WillRepeatedly(testing::ReturnRef(collection));

		EXPECT_CALL(*m_Settings, Get(QString("Preferences/Books/KeepHistory"), testing::Matcher<const QVariant&>(testing::_))).Times(2).WillRepeatedly(testing::Return(false));
		EXPECT_CALL(*m_DatabaseProvider, GetDatabaseWritable).WillOnce(testing::Return(CreateDatabase<DB::IDatabaseWritable>()));
	}

	std::shared_ptr<IDataProvider> CreateProvider(bool hasActiveCollection = true)
	{
		EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).WillRepeatedly(testing::Return(hasActiveCollection));
		if (hasActiveCollection)
			SetupActiveCollection();

		return di.Resolve<IDataProvider>();
	}

	QString GetNavigationId(const NavigationMode navigationMode)
	{
		switch (navigationMode)
		{
			case NavigationMode::Authors:
				return QString::number(authorId);
			case NavigationMode::Series:
				return QString::number(seriesId);
			case NavigationMode::Genres:
				return genreCode;
			case NavigationMode::Keywords:
				return QString::number(keywordId);
			case NavigationMode::Reviews:
				return "197401";
			default:
				break;
		}
		return {};
	}

	void SetupTest(const NavigationMode navigationMode, const QString& navigationId)
	{
		switch (navigationMode)
		{
			case NavigationMode::Authors:
				return SetupAuthorsTest(navigationId);
			case NavigationMode::Reviews:
				return SetupReviewsTest(navigationId);
			default:
				break;
		}
	}

	void SetupAuthorsTest(const QString&)
	{
		EXPECT_CALL(*m_AuthorAnnotationController, SetAuthor).Times(3);
	}

	void SetupReviewsTest(const QString& navigationId)
	{
		EXPECT_CALL(*m_DatabaseProvider, GetDatabaseWritable).Times(3).WillRepeatedly([] {
			return CreateDatabase<DB::IDatabaseWritable>();
		});

		temporaryDir = std::make_unique<QTemporaryDir>();
		collection.SetAdditionalFolder(temporaryDir->path());
		QDir(temporaryDir->filePath(Inpx::REVIEWS_FOLDER)).mkpath(".");
		const auto folder = collection.GetAdditionalFolder() + "/" + Inpx::REVIEWS_FOLDER + "/" + navigationId + ".7z";

		const auto zipFiles = Zip::CreateZipFileController();
		zipFiles->AddFile(QString("%1#%2").arg(bookFolderTitle, bookFileName), R"([{"name":"reviewer name", "text": "review text", "time": "1974-01-01 00:00:00"}])");

		Zip zip(folder, Zip::Format::SevenZip);
		zip.Write(*zipFiles);
	}
};

#undef DATAP_ROVIDER_TEST_MOCK_ITEMS_X_MACRO

TEST_F(DataProviderTest, CreateNoActiveCollections)
{
	auto dataProvider = CreateProvider(false);
	ASSERT_TRUE(!!dataProvider);
}

TEST_F(DataProviderTest, Create)
{
	auto dataProvider = CreateProvider();
	ASSERT_TRUE(!!dataProvider);
}

TEST_F(DataProviderTest, RequestBooksStub)
{
	auto dataProvider = CreateProvider();
	ASSERT_TRUE(!!dataProvider);

	QEventLoop eventLoop;
	dataProvider->SetBookRequestCallback([&](auto item) {
		EXPECT_FALSE(!!item);
		eventLoop.exit();
	});
	dataProvider->RequestBooks();
	eventLoop.exec();
}

TEST_F(DataProviderTest, GetNavigationMode)
{
	auto dataProvider = CreateProvider();
	ASSERT_TRUE(!!dataProvider);
	EXPECT_EQ(dataProvider->GetNavigationMode(), NavigationMode::Unknown);
	const auto checkNavigationMode = [&](NavigationMode navigationMode) {
		EXPECT_NO_THROW(dataProvider->SetNavigationMode(navigationMode));
		EXPECT_EQ(dataProvider->GetNavigationMode(), navigationMode);
	};
#define NAVIGATION_MODE_ITEM(NAME) checkNavigationMode(NavigationMode::NAME);
	NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
}

TEST_F(DataProviderTest, GetNavigationID)
{
	auto dataProvider = CreateProvider();
	ASSERT_TRUE(!!dataProvider);
	EXPECT_TRUE(dataProvider->GetNavigationID().isEmpty());

	dataProvider->SetNavigationId("42");
	EXPECT_EQ(dataProvider->GetNavigationID(), "42");
}

namespace DataProviderRequestBooks {

struct Item
{
	bool           joinSameTitle;
	QString        flagsAccumulationMode;
	bool           filterEnabled;
	NavigationMode navigationMode;
	ViewMode       viewMode;
	bool           navigationIdForce;
};

struct DataProviderRequestBooksTest
    : DataProviderTest
    , testing::WithParamInterface<Item>
{
};

INSTANTIATE_TEST_SUITE_P(
	DataProviderRequestBooksTests,
	DataProviderRequestBooksTest,
	testing::Values(
		Item { true, "Or", true, NavigationMode::Reviews, ViewMode::Tree, false },
		Item { false, "And", false, NavigationMode::Authors, ViewMode::List, false },
		Item { false, "Or", false, NavigationMode::Authors, ViewMode::Tree, false },
		Item { false, "Or", true, NavigationMode::Series, ViewMode::List, false },
		Item { false, "And", true, NavigationMode::Series, ViewMode::Tree, false },
		Item { true, "Or", false, NavigationMode::Genres, ViewMode::List, false },
		Item { true, "And", false, NavigationMode::Genres, ViewMode::Tree, false },
		Item { true, "And", true, NavigationMode::Keywords, ViewMode::List, false },
		Item { true, "Or", true, NavigationMode::Keywords, ViewMode::Tree, false }
	)
);

TEST_P(DataProviderRequestBooksTest, Test)
{
	auto dataProvider = CreateProvider();
	ASSERT_TRUE(!!dataProvider);

	const auto& [joinSameTitle, flagsAccumulationMode, filterEnabled, navigationMode, viewMode, navigationIdForce] = GetParam();

	QEventLoop eventLoop;
	dataProvider->SetBookRequestCallback([&](auto item) {
		EXPECT_TRUE(!!item);
		if (navigationMode == NavigationMode::Series)
			item->GetChild(0)->SetCheckState(Qt::Checked);
		eventLoop.exit();
	});

	EXPECT_CALL(*m_DatabaseProvider, Execute).Times(3).WillRepeatedly([](auto&& task, int) {
		auto db     = CreateDatabase<DB::IDatabase>();
		auto result = task.task(*db);
		result(0);
		return 0;
	});

	EXPECT_CALL(*m_Settings, Get(QString("Preferences/Books/JoinBooksWithSameTitles"), testing::Matcher<const QVariant&>(testing::_))).WillRepeatedly(testing::Return(joinSameTitle));
	EXPECT_CALL(*m_FilterProvider, GetFlagsAccumulationMode).WillRepeatedly(testing::Return(flagsAccumulationMode));
	EXPECT_CALL(*m_FilterProvider, IsFilterEnabled).WillRepeatedly(testing::Return(filterEnabled));

	auto navigationId = GetNavigationId(navigationMode);
	ASSERT_FALSE(navigationId.isEmpty());
	SetupTest(navigationMode, navigationId);

	testing::StrictMock<MockBookInfoProviderObserver> observer;
	EXPECT_CALL(observer, OnNavigationModeChanged);
	EXPECT_CALL(observer, OnBooksSelected).Times(4);

	EXPECT_NO_THROW(dataProvider->RegisterObserver(&observer));
	EXPECT_NO_THROW(dataProvider->SetNavigationMode(navigationMode));
	EXPECT_NO_THROW(dataProvider->SetNavigationId(navigationId, navigationIdForce));
	EXPECT_NO_THROW(dataProvider->SetBooksViewMode(viewMode));
	eventLoop.exec();

	EXPECT_CALL(*m_Settings, Get(QString("Preferences/Books/KeepCheck"), testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(true)).WillOnce(testing::Return(false));
	EXPECT_NO_THROW(dataProvider->SetNavigationId(std::move(navigationId), true));
	eventLoop.exec();

	EXPECT_NO_THROW(dataProvider->RequestBooks());
	eventLoop.exec();

	EXPECT_NO_THROW(dataProvider->RequestBooks(true));
	eventLoop.exec();

	const auto bookInfo = dataProvider->GetBookInfo(bookId);
	EXPECT_TRUE(!!bookInfo.book);
	EXPECT_FALSE(bookInfo.authors.empty());
	EXPECT_FALSE(bookInfo.genres.empty());

	EXPECT_NO_THROW(dataProvider->RequestRoot());
	EXPECT_NO_THROW(dataProvider->UnregisterObserver(&observer));
}

} // namespace DataProviderRequestBooks

namespace DataProviderRequestNavigation {

TEST_F(DataProviderTest, RequestNavigation)
{
	auto dataProvider = CreateProvider();
	ASSERT_TRUE(!!dataProvider);

	QEventLoop eventLoop;
	dataProvider->SetNavigationRequestCallback([&](auto item) {
		EXPECT_TRUE(!!item);
		eventLoop.exit();
	});

	EXPECT_CALL(*m_DatabaseProvider, Execute).Times(2).WillRepeatedly([](auto&& task, int) {
		auto db     = CreateDatabase<DB::IDatabase>();
		auto result = task.task(*db);
		result(0);
		return 0;
	});

	dataProvider->SetNavigationMode(NavigationMode::Authors);

	dataProvider->RequestNavigation();
	eventLoop.exec();

	dataProvider->RequestNavigation();
	eventLoop.exec();

	dataProvider->RequestNavigation(true);
	eventLoop.exec();
}

} // namespace DataProviderRequestNavigation

} // namespace
