#include <QBrush>

#include <mock/logic/MockFileSystemController.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/ILibRateProvider.h"

#include "logic/di_logic.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockZipFactory.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

namespace Simple {

struct LibRateProviderSimpleTest : testing::Test
{
#define LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(Settings)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

	std::shared_ptr<ILibRateProvider> libRateProvider;

	void SetUp() override
	{
		EXPECT_CALL(*m_Settings, Get(QString { "Preferences/LibRate/precision" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce([](const QString&, const QVariant& defaultValue) {
			return defaultValue;
		});
		libRateProvider = di.Resolve<ILibRateProvider>();
		ASSERT_TRUE(!!libRateProvider);
	}

#undef LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
};

TEST_F(LibRateProviderSimpleTest, GetLibRate)
{
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "1"), 1.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "2"), 2.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "3"), 3.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "4"), 4.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "5"), 5.0);
}

TEST_F(LibRateProviderSimpleTest, GetLibRateString)
{
	EXPECT_FALSE(libRateProvider->GetLibRateString(42, {}).isValid());
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "1"), "1");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "2"), "2");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "3"), "3");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "4"), "4");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "5"), "5");
}

TEST_F(LibRateProviderSimpleTest, GetForegroundBrush)
{
	EXPECT_FALSE(libRateProvider->GetForegroundBrush(42, {}).isValid());
}

} // namespace Simple

namespace DoubleFake {

struct LibRateProviderDoubleFakeTest : testing::Test
{
#define LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(Settings)                                      \
	X(CollectionProvider)                            \
	X(DatabaseProvider)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

	std::shared_ptr<ILibRateProvider> libRateProvider;

	void SetUp() override
	{
		EXPECT_CALL(*m_Settings, Get(QString { "Preferences/LibRate/precision" }, testing::Matcher<const QVariant&>(testing::_))).Times(2).WillRepeatedly(testing::Return(1));
		EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).Times(testing::AnyNumber()).WillOnce(testing::Return(false));

		auto groupSettings = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*groupSettings, GetKeys).WillOnce(testing::Return(QStringList {}));
		EXPECT_CALL(*m_Settings, CreateGroupSettings).WillOnce(testing::Return(std::move(groupSettings)));

		libRateProvider = di.Resolve<ILibRateProvider>();
		ASSERT_TRUE(!!libRateProvider);
	}

#undef LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
};

TEST_F(LibRateProviderDoubleFakeTest, GetLibRate)
{
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "1.1"), 1.1);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "2.22"), 2.22);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "3.333"), 3.333);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "4.4444"), 4.4444);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(42, "5.55555"), 5.55555);
}

TEST_F(LibRateProviderDoubleFakeTest, GetLibRateString)
{
	EXPECT_FALSE(libRateProvider->GetLibRateString(42, {}).isValid());
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "1.1"), "1.1");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "2.22"), "2.2");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "3.333"), "3.3");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "4.4444"), "4.4");
	EXPECT_EQ(libRateProvider->GetLibRateString(42, "5.55555"), "5.6");
}

TEST_F(LibRateProviderDoubleFakeTest, GetForegroundBrush)
{
	EXPECT_FALSE(libRateProvider->GetForegroundBrush(42, {}).isValid());
}

} // namespace DoubleFake

namespace Double {

struct LibRateProviderDoubleTest : testing::Test
{
#define LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(Settings)                                      \
	X(ZipFactory)                                    \
	X(CollectionProvider)                            \
	X(DatabaseProvider)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

	std::shared_ptr<DB::IDatabase> database { CreateDatabase<DB::IDatabase>() };
	CollectionContent              collectionContent { GetCollectionContent(*database) };

	CollectionTest collection;

	std::string json;
	ptrdiff_t   jsonPosition { 0 };

	void SetUp() override
	{
		EXPECT_CALL(*m_Settings, Get(QString { "Preferences/LibRate/precision" }, testing::Matcher<const QVariant&>(testing::_))).Times(3).WillRepeatedly(testing::Return(2));
		EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).Times(testing::AnyNumber()).WillOnce(testing::Return(true));
		EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).Times(testing::AnyNumber()).WillOnce(testing::ReturnRef(collection));

		auto groupSettings = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*groupSettings, GetKeys).WillOnce(testing::Return(QStringList { "1", "5" }));
		EXPECT_CALL(*groupSettings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(0x111111)).WillOnce(testing::Return(0x555555));
		EXPECT_CALL(*m_Settings, CreateGroupSettings).WillOnce(testing::Return(std::move(groupSettings)));
	}

#undef LIB_RATE_PROVIDER_TEST_MOCK_ITEMS_X_MACRO

	void TestStub() const
	{
		const auto libRateProvider = di.Resolve<ILibRateProvider>();
		ASSERT_TRUE(!!libRateProvider);

		EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "1.1"), 1.1);
		EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "2"), 2.0);
		EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "3"), 3.0);
		EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "4"), 4.0);
		EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "5"), 5.0);
		EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(100500, "2.34567"), 2.34567);

		EXPECT_FALSE(libRateProvider->GetLibRateString(collectionContent.bookId, {}).isValid());
		EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "1"), "1.00");
		EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "2"), "2.00");
		EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "3"), "3.00");
		EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "4"), "4.00");
		EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "5"), "5.00");
		EXPECT_EQ(libRateProvider->GetLibRateString(1005001, "2.34567"), "2.35");

		EXPECT_FALSE(libRateProvider->GetForegroundBrush(collectionContent.bookId, {}).isValid());
	}

	void PrepareTest()
	{
		auto zip       = std::make_unique<testing::StrictMock<MockZip>>();
		auto zipStream = std::make_unique<testing::StrictMock<MockZipStream>>();
		auto stream    = std::make_unique<testing::StrictMock<MockIODevice>>();
		EXPECT_CALL(*stream, readData).Times(testing::AnyNumber()).WillRepeatedly([this](char* data, const qint64 length) {
			const auto size = std::min(length, static_cast<qint64>(std::distance(std::next(json.cbegin(), jsonPosition), json.cend())));
			std::copy(std::next(json.cbegin(), jsonPosition), std::next(json.cbegin(), jsonPosition + size), data);
			jsonPosition += size;
			return size;
		});
		EXPECT_CALL(*zipStream, GetStream).WillOnce([stream = std::move(stream)]() -> QIODevice& {
			EXPECT_CALL(*stream, DoOpen).WillOnce(testing::Return(true));
			stream->open(QIODevice::ReadOnly);
			return *stream;
		});
		EXPECT_CALL(*zip, Read).WillOnce(testing::Return(std::move(zipStream)));
		EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(std::move(zip)));
	}
};

TEST_F(LibRateProviderDoubleTest, ArchiveNotFound)
{
	EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(nullptr));
	TestStub();
}

TEST_F(LibRateProviderDoubleTest, BadJson)
{
	json = "abc";
	PrepareTest();
	TestStub();
}

TEST_F(LibRateProviderDoubleTest, NotArrayJson)
{
	json = R"({"value": "abc"})";
	PrepareTest();
	TestStub();
}

TEST_F(LibRateProviderDoubleTest, EmptyJson)
{
	json = "[]";
	PrepareTest();
	EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));
	TestStub();
}

TEST_F(LibRateProviderDoubleTest, Test)
{
	json = R"([{"count":4,"file":"100500.fb2","folder":"1.zip","sum":16}])";
	PrepareTest();
	EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));

	const auto libRateProvider = di.Resolve<ILibRateProvider>();
	ASSERT_TRUE(!!libRateProvider);

	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "1"), 4.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "2"), 4.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "3"), 4.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "4"), 4.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(collectionContent.bookId, "5"), 4.0);
	EXPECT_DOUBLE_EQ(libRateProvider->GetLibRate(100500, "2.3456"), 2.3456);

	EXPECT_TRUE(libRateProvider->GetLibRateString(collectionContent.bookId, {}).isValid());
	EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "1"), "4.00");
	EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "2"), "4.00");
	EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "3"), "4.00");
	EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "4"), "4.00");
	EXPECT_EQ(libRateProvider->GetLibRateString(collectionContent.bookId, "5"), "4.00");
	EXPECT_EQ(libRateProvider->GetLibRateString(1005001, "2.3456"), "2.35");

	EXPECT_EQ(libRateProvider->GetForegroundBrush(collectionContent.bookId, {}).value<QBrush>().color(), QColor(0x444444));
}

} // namespace Double

} // namespace
