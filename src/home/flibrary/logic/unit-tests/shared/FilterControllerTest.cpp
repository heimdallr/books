#include <mock/common/MockAbstractItemModel.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "database/interface/ITransaction.h"

#include "interface/logic/IFilterController.h"

#include "logic/di_logic.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockFilterController.h"
#include "mock/logic/MockFilterProvider.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

template <NavigationMode M>
using NavigationTag = std::integral_constant<NavigationMode, M>;

template <typename T>
void SetFlag(DB::IDatabaseWritable& db, const std::string_view command, const T& id)
{
	const auto tr = db.CreateTransaction();
	tr->CreateCommand(command)->Execute(id);
	tr->Commit();
}

template <typename>
QString GetId(const CollectionContent& content) = delete;

template <>
QString GetId<NavigationTag<NavigationMode::Authors>>(const CollectionContent& content)
{
	return QString::number(content.authorId);
}

template <>
QString GetId<NavigationTag<NavigationMode::Series>>(const CollectionContent& content)
{
	return QString::number(content.seriesId);
}

template <>
QString GetId<NavigationTag<NavigationMode::Genres>>(const CollectionContent& content)
{
	return content.genreCode;
}

template <>
QString GetId<NavigationTag<NavigationMode::Keywords>>(const CollectionContent& content)
{
	return QString::number(content.keywordId);
}

template <>
QString GetId<NavigationTag<NavigationMode::Languages>>(const CollectionContent& content)
{
	return content.language;
}

template <typename T>
QString PrepareFlags(DB::IDatabaseWritable&, const CollectionContent&) = delete;

template <>
QString PrepareFlags<NavigationTag<NavigationMode::Authors>>(DB::IDatabaseWritable& db, const CollectionContent& content)
{
	SetFlag(db, "update Authors set Flags = 1 where AuthorID = ?", content.authorId);
	return GetId<NavigationTag<NavigationMode::Authors>>(content);
}

template <>
QString PrepareFlags<NavigationTag<NavigationMode::Series>>(DB::IDatabaseWritable& db, const CollectionContent& content)
{
	SetFlag(db, "update Series set Flags = 1 where SeriesID = ?", content.seriesId);
	return GetId<NavigationTag<NavigationMode::Series>>(content);
}

template <>
QString PrepareFlags<NavigationTag<NavigationMode::Genres>>(DB::IDatabaseWritable& db, const CollectionContent& content)
{
	SetFlag(db, "update Genres set Flags = 1 where GenreCode = ?", content.genreCode);
	return GetId<NavigationTag<NavigationMode::Genres>>(content);
}

template <>
QString PrepareFlags<NavigationTag<NavigationMode::Keywords>>(DB::IDatabaseWritable& db, const CollectionContent& content)
{
	SetFlag(db, "update Keywords set Flags = 1 where KeywordID = ?", content.keywordId);
	return GetId<NavigationTag<NavigationMode::Keywords>>(content);
}

template <>
QString PrepareFlags<NavigationTag<NavigationMode::Languages>>(DB::IDatabaseWritable& db, const CollectionContent& content)
{
	SetFlag(db, "update Languages set Flags = 1 where LanguageCode = ?", content.language);
	return GetId<NavigationTag<NavigationMode::Languages>>(content);
}

struct FilterControllerTest : testing::Test
{
#define FILTER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(DatabaseProvider)                              \
	X(Settings)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	FILTER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		FILTER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef MENU_CUSTOMIZER_TEST_MOCK_ITEMS_X_MACRO

	std::shared_ptr<DB::IDatabaseWritable> databaseWritable { CreateDatabase<DB::IDatabaseWritable>() };
	std::shared_ptr<DB::IDatabase>         database { CreateDatabase<DB::IDatabase>() };
	CollectionContent                      collectionContent { GetCollectionContent(*database) };

	std::shared_ptr<IFilterController> filterController;

	void SetUp() override
	{
		filterController = di.Resolve<IFilterController>();
		ASSERT_TRUE(!!filterController);
	}
};

TEST_F(FilterControllerTest, Enabled)
{
	testing::StrictMock<MockFilterProviderObserver> observer;
	EXPECT_CALL(observer, OnFilterEnabledChanged).Times(2);

	EXPECT_NO_THROW(filterController->RegisterObserver(&observer));

	EXPECT_CALL(*m_Settings, Get(QString { "ui/View/UniFilter/enabled" }, testing::Matcher<const QVariant&>(testing::_)))
		.WillOnce(testing::Return(false))
		.WillOnce(testing::Return(true))
		.WillOnce(testing::Return(false));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/enabled" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/enabled" }, QVariant { false }, true));
	EXPECT_FALSE(filterController->IsFilterEnabled());
	EXPECT_NO_THROW(filterController->SetFilterEnabled(true));
	EXPECT_TRUE(filterController->IsFilterEnabled());
	EXPECT_NO_THROW(filterController->SetFilterEnabled(false));
	EXPECT_FALSE(filterController->IsFilterEnabled());

	EXPECT_NO_THROW(filterController->UnregisterObserver(&observer));
}

TEST_F(FilterControllerTest, HideUnrated)
{
	EXPECT_CALL(*m_Settings, Get(QString { "ui/View/UniFilter/Rating/HideUnrated" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_FALSE(filterController->HideUnrated());
	EXPECT_TRUE(filterController->HideUnrated());
}

TEST_F(FilterControllerTest, IsMinimumRateEnabled)
{
	EXPECT_CALL(*m_Settings, Get(QString { "ui/View/UniFilter/Rating/Minimum/Enabled" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_FALSE(filterController->IsMinimumRateEnabled());
	EXPECT_TRUE(filterController->IsMinimumRateEnabled());
}

TEST_F(FilterControllerTest, IsMaximumRateEnabled)
{
	EXPECT_CALL(*m_Settings, Get(QString { "ui/View/UniFilter/Rating/Maximum/Enabled" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_FALSE(filterController->IsMaximumRateEnabled());
	EXPECT_TRUE(filterController->IsMaximumRateEnabled());
}

TEST_F(FilterControllerTest, GetMinimumRate)
{
	EXPECT_CALL(*m_Settings, Get(QString { "ui/View/UniFilter/Rating/Minimum/Value" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(2)).WillOnce(testing::Return(4));
	EXPECT_EQ(filterController->GetMinimumRate(), 2);
	EXPECT_EQ(filterController->GetMinimumRate(), 4);
}

TEST_F(FilterControllerTest, GetMaximumRate)
{
	EXPECT_CALL(*m_Settings, Get(QString { "ui/View/UniFilter/Rating/Maximum/Value" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(3)).WillOnce(testing::Return(5));
	EXPECT_EQ(filterController->GetMaximumRate(), 3);
	EXPECT_EQ(filterController->GetMaximumRate(), 5);
}

TEST_F(FilterControllerTest, SetRating)
{
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/HideUnrated" }, QVariant { false }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Minimum/Enabled" }, QVariant { false }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Maximum/Enabled" }, QVariant { false }, true));
	EXPECT_NO_THROW(filterController->SetRating(std::nullopt, std::nullopt, false));

	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/HideUnrated" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Minimum/Enabled" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Maximum/Enabled" }, QVariant { false }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Minimum/Value" }, QVariant { 2 }, true));
	EXPECT_NO_THROW(filterController->SetRating(2, std::nullopt, true));

	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/HideUnrated" }, QVariant { false }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Minimum/Enabled" }, QVariant { false }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Maximum/Enabled" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Maximum/Value" }, QVariant { 5 }, true));
	EXPECT_NO_THROW(filterController->SetRating(std::nullopt, 5, false));

	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/HideUnrated" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Minimum/Enabled" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Maximum/Enabled" }, QVariant { true }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Minimum/Value" }, QVariant { 3 }, true));
	EXPECT_CALL(*m_Settings, Set(QString { "ui/View/UniFilter/Rating/Maximum/Value" }, QVariant { 4 }, true));
	EXPECT_NO_THROW(filterController->SetRating(3, 4, true));
}

template <typename T>
struct FilterControllerTestT : FilterControllerTest
{
	void GetFlagTest() const
	{
		const auto flags = this->filterController->GetFlags(T::value, { "42", "17", "100500" });
		EXPECT_THAT(flags, testing::Each(IDataItem::Flags::None));
	}

	static void SetFlagsTest()
	{
		SUCCEED();
	}

	static void SetNavigationItemFlagsTest(void (IFilterController::*)(NavigationMode, QStringList, IDataItem::Flags, IFilterController::Callback))
	{
		SUCCEED();
	}

	static void HideFilteredTest()
	{
		SUCCEED();
	}
};

template <typename T, typename... U>
concept IsAnyOf = (std::same_as<T, U> || ...);

template <typename T>
	requires IsAnyOf<
		T,
		NavigationTag<NavigationMode::Authors>,
		NavigationTag<NavigationMode::Series>,
		NavigationTag<NavigationMode::Genres>,
		NavigationTag<NavigationMode::Keywords>,
		NavigationTag<NavigationMode::Languages>>
struct FilterControllerTestT<T> : FilterControllerTest
{
	void GetFlagTest() const
	{
		EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));
		const auto flags = filterController->GetFlags(T::value, { PrepareFlags<T>(*databaseWritable, collectionContent), "100500" });
		ASSERT_EQ(flags.size(), 2);
		EXPECT_EQ(flags[0], IDataItem::Flags::Filtered);
		EXPECT_EQ(flags[1], IDataItem::Flags::None);
	}

	void SetFlagsTest() const
	{
		testing::StrictMock<MockFilterProviderObserver> observer;
		EXPECT_CALL(observer, OnFilterNavigationChanged);
		filterController->RegisterObserver(&observer);

		EXPECT_NO_THROW(filterController->SetFlags(T::value, GetId<T>(collectionContent), IDataItem::Flags::BooksFiltered));
		EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).WillOnce([this](auto&& task, int) {
			task.task (*databaseWritable)(0);
			return 0;
		});

		EXPECT_NO_THROW(filterController->Apply());
	}

	void SetNavigationItemFlagsTest(void (IFilterController::*invoker)(NavigationMode, QStringList, IDataItem::Flags, IFilterController::Callback)) const
	{
		testing::StrictMock<MockFilterProviderObserver> observer;
		filterController->RegisterObserver(&observer);

		EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).Times(3).WillRepeatedly([this](auto&& task, int) {
			task.task (*databaseWritable)(0);
			return 0;
		});
		bool called = false;
		EXPECT_NO_THROW(std::invoke(invoker, std::ref(*filterController), T::value, QStringList { PrepareFlags<T>(*databaseWritable, collectionContent) }, IDataItem::Flags::Multiple, [&] {
			called = true;
		}));
		EXPECT_TRUE(called);

		EXPECT_CALL(observer, OnFilterNavigationChanged);
		called = false;
		EXPECT_NO_THROW(std::invoke(invoker, std::ref(*filterController), T::value, QStringList { PrepareFlags<T>(*databaseWritable, collectionContent) }, IDataItem::Flags::Filtered, [&] {
			called = true;
		}));
		EXPECT_TRUE(called);

		EXPECT_CALL(observer, OnFilterBooksChanged);
		called = false;

		EXPECT_NO_THROW(std::invoke(invoker, std::ref(*filterController), T::value, QStringList { PrepareFlags<T>(*databaseWritable, collectionContent) }, IDataItem::Flags::BooksFiltered, [&] {
			called = true;
		}));
		EXPECT_TRUE(called);
	}

	void HideFilteredTest() const
	{
		testing::StrictMock<MockAbstractItemModel> model;

		auto callback = std::make_shared<testing::StrictMock<MockFilterControllerCallback>>();

		EXPECT_CALL(*m_DatabaseProvider, Execute).Times(2).WillRepeatedly([this](auto&& task, int) {
			task.task (*databaseWritable)(0);
			return 0;
		});

		EXPECT_CALL(*callback, OnStarted);
		EXPECT_CALL(*callback, OnFinished);
		filterController->HideFiltered(T::value, &model, callback);

		callback.reset();
		filterController->HideFiltered(T::value, nullptr, callback);
	}
};

constexpr std::array ALL_NAVIGATION_MODES = {
#define NAVIGATION_MODE_ITEM(NAME) NavigationMode::NAME,
	NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
};

template <std::size_t... Is>
auto MakeNavigationModeTypes(std::index_sequence<Is...>)
{
	return ::testing::Types<NavigationTag<ALL_NAVIGATION_MODES[Is]>...> {};
}

using NavigationModeTypes = decltype(MakeNavigationModeTypes(std::make_index_sequence<ALL_NAVIGATION_MODES.size()> {}));

struct NavigationNameGenerator
{
	template <typename T>
	static constexpr std::string GetName(int)
	{
#define NAVIGATION_MODE_ITEM(NAME) if constexpr (T::value == NavigationMode::NAME) return #NAME;
		NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
	}
};

TYPED_TEST_SUITE(FilterControllerTestT, NavigationModeTypes, NavigationNameGenerator);

TYPED_TEST(FilterControllerTestT, GetFlagsEmpty)
{
	EXPECT_CALL(*this->m_Settings, Get(QString { "ui/View/UniFilter/enabled" }, testing::Matcher<const QVariant&>(testing::_))).WillRepeatedly(testing::Return(false));
	EXPECT_TRUE(this->filterController->GetFlags(TypeParam::value, {}).empty());
	EXPECT_EQ(this->filterController->GetFlags(TypeParam::value, { "42" }), std::vector { IDataItem::Flags::None });
	const auto flags = this->filterController->GetFlags(TypeParam::value, { "42", "17", "100500" });
	EXPECT_THAT(flags, testing::Each(IDataItem::Flags::None));
}

TYPED_TEST(FilterControllerTestT, GetFlags)
{
	EXPECT_CALL(*this->m_Settings, Get(QString { "ui/View/UniFilter/enabled" }, testing::Matcher<const QVariant&>(testing::_))).WillRepeatedly(testing::Return(true));
	FilterControllerTestT<TypeParam>::GetFlagTest();
}

TYPED_TEST(FilterControllerTestT, FlagsAccumulationMode)
{
	EXPECT_CALL(*this->m_Settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "Or" })).WillOnce(testing::Return(QVariant { "And" }));
	EXPECT_EQ(this->filterController->GetFlagsAccumulationMode(TypeParam::value), "Or");
	EXPECT_EQ(this->filterController->GetFlagsAccumulationMode(TypeParam::value), "And");

	EXPECT_CALL(*this->m_Settings, Set(testing::_, QVariant { QString { "Or" } }, true));
	EXPECT_NO_THROW(this->filterController->SetFlagsAccumulationMode(TypeParam::value, "Or"));
}

TYPED_TEST(FilterControllerTestT, SetFlags)
{
	FilterControllerTestT<TypeParam>::SetFlagsTest();
}

TYPED_TEST(FilterControllerTestT, SetNavigationItemFlags)
{
	FilterControllerTestT<TypeParam>::SetNavigationItemFlagsTest(&IFilterController::SetNavigationItemFlags);
}

TYPED_TEST(FilterControllerTestT, SetClearNavigationItemFlags)
{
	FilterControllerTestT<TypeParam>::SetNavigationItemFlagsTest(&IFilterController::ClearNavigationItemFlags);
}

TYPED_TEST(FilterControllerTestT, HideFiltered)
{
	FilterControllerTestT<TypeParam>::HideFilteredTest();
}

} // namespace
