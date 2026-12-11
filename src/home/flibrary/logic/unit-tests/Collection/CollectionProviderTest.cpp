#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "fnd/Settings.h"

#include "database/interface/IDatabase.h"

#include "interface/logic/ICollectionController.h"
#include "interface/logic/ICollectionProvider.h"

#include "logic/Collection/CollectionImpl.h"
#include "logic/di_logic.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockLogicFactory.h"
#include "mock/logic/MockTaskQueue.h"
#include "mock/ui/MockUiFactory.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;
using namespace HomeCompa;

#define COLLECTION_PROVIDER_TEST_MOCK_ITEMS_X_MACRO             \
COLLECTION_PROVIDER_TEST_MOCK_ITEM(LogicFactory)                \
COLLECTION_PROVIDER_TEST_MOCK_ITEM(TaskQueue)                   \
COLLECTION_PROVIDER_TEST_MOCK_ITEM(UiFactory)

struct CollectionProviderTest : testing::Test
{
	std::shared_ptr<SettingsFactory::AbstractSettings> settings { SettingsFactory::CreateMemory("MyOrg", "MyProj") };
#define COLLECTION_PROVIDER_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	COLLECTION_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
#undef COLLECTION_PROVIDER_TEST_MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define COLLECTION_PROVIDER_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		COLLECTION_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
#undef COLLECTION_PROVIDER_TEST_MOCK_ITEM
		builder.registerInstance(settings).as<ISettings>();
	} };

	std::vector<CollectionTest> collections { CollectionTest("file:my_shared_mem_db1?mode=memory&cache=shared"), CollectionTest("file:my_shared_mem_db2?mode=memory&cache=shared") };

	void CreateCollections() const
	{
		for (const auto& collection : collections)
			CollectionImpl::Serialize(collection, *settings);
		CollectionImpl::SetActive(*settings, collections.front().id);
	}
};

TEST_F(CollectionProviderTest, Create)
{
	const auto collectionProvider = di.Resolve<ICollectionProvider>();
	ASSERT_TRUE(!!collectionProvider);
}

TEST_F(CollectionProviderTest, NoActive)
{
	const auto collectionProvider = di.Resolve<ICollectionProvider>();
	EXPECT_FALSE(collectionProvider->ActiveCollectionExists());
	EXPECT_TRUE(collectionProvider->IsEmpty());
	EXPECT_TRUE(collectionProvider->GetCollections().empty());
	EXPECT_TRUE(collectionProvider->GetActiveCollectionId().isEmpty());

	EXPECT_FALSE(collectionProvider->IsCollectionNameExists(collections.front().name));
	EXPECT_TRUE(collectionProvider->GetCollectionDatabaseName(collections.front().GetDatabase()).isEmpty());

	EXPECT_FALSE(collectionProvider->IsCollectionNameExists(collections.back().name));
	EXPECT_TRUE(collectionProvider->GetCollectionDatabaseName(collections.back().GetDatabase()).isEmpty());

	EXPECT_DEBUG_DEATH(std::ignore = collectionProvider->GetActiveCollection(), "");
}

TEST_F(CollectionProviderTest, Active)
{
	ASSERT_NO_THROW(CreateCollections());

	const auto collectionProvider = di.Resolve<ICollectionProvider>();
	EXPECT_TRUE(collectionProvider->ActiveCollectionExists());
	EXPECT_FALSE(collectionProvider->IsEmpty());
	EXPECT_FALSE(collectionProvider->GetCollections().empty());

	EXPECT_TRUE(collectionProvider->IsCollectionNameExists(collections.front().name));
	EXPECT_EQ(collectionProvider->GetCollectionDatabaseName(collections.front().GetDatabase()), collections.front().name);

	EXPECT_TRUE(collectionProvider->IsCollectionNameExists(collections.back().name));
	EXPECT_EQ(collectionProvider->GetCollectionDatabaseName(collections.back().GetDatabase()), collections.back().name);

	const auto activeCollectionId = collectionProvider->GetActiveCollectionId();
	EXPECT_EQ(activeCollectionId, collections.front().id);
	EXPECT_EQ(activeCollectionId, collectionProvider->GetActiveCollection().id);
}

TEST_F(CollectionProviderTest, HasInpx)
{
	QTemporaryDir dir;

	const auto collectionProvider = di.Resolve<ICollectionProvider>();
	EXPECT_FALSE(collectionProvider->IsCollectionFolderHasInpx(dir.path()));

	ASSERT_TRUE(QFile(dir.filePath("1.inpx")).open(QIODevice::WriteOnly));
	EXPECT_TRUE(collectionProvider->IsCollectionFolderHasInpx(dir.path()));
}

TEST_F(CollectionProviderTest, Observer)
{
	ASSERT_NO_THROW(CreateCollections());

	testing::StrictMock<MockCollectionsObserver> observer;

	const auto collectionProvider = di.Resolve<ICollectionProvider>();
	ASSERT_NO_THROW(collectionProvider->RegisterObserver(&observer));

	ASSERT_EQ(collectionProvider->GetActiveCollectionId(), collections.front().id);

	const auto collectionController = di.Resolve<ICollectionController>();
	EXPECT_CALL(observer, OnActiveCollectionChanged);
	collectionController->SetActiveCollection(collections.back().id);

	ASSERT_NO_THROW(collectionProvider->UnregisterObserver(&observer));
	EXPECT_EQ(collectionProvider->GetActiveCollectionId(), collections.front().id);
}

TEST_F(CollectionProviderTest, GetCollectionStatistics)
{
	ASSERT_NO_THROW(CreateCollections());
	const auto collectionProvider = di.Resolve<ICollectionProvider>();

	const auto db = CreateDatabase<DB::IDatabase>();
	EXPECT_FALSE(collectionProvider->GetCollectionStatistics(*db).isEmpty());
	EXPECT_FALSE(collectionProvider->GetCollectionStatistics(*db, true).isEmpty());
}

} // namespace
