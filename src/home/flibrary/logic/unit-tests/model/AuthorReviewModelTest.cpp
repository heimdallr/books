#include <QAbstractItemModel>

#include <gtest/gtest.h>

#include "database/interface/ITransaction.h"

#include "interface/constants/SettingsConstant.h"
#include "interface/logic/AuthorReviewModelRole.h"
#include "interface/logic/IModelProvider.h"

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

struct AuthorReviewModelTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
	X(DatabaseProvider)       \
	X(CollectionProvider)     \
	X(ZipFactory)             \
	X(Settings)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

	std::shared_ptr<DB::IDatabaseWritable> databaseWritable { CreateDatabase<DB::IDatabaseWritable>() };
	std::unique_ptr<DB::IDatabase>         database { CreateDatabase<DB::IDatabase>() };
	const CollectionContent                collectionContent { GetCollectionContent(*database) };

	std::shared_ptr<IModelProvider> modelProvider;

	void SetUp() override
	{
		modelProvider = di.Resolve<IModelProvider>();
		ASSERT_TRUE(!!modelProvider);
	}
};

TEST_F(AuthorReviewModelTest, NoCollectionStub)
{
	EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::SHOW_REMOVED_BOOKS_KEY }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).WillOnce(testing::Return(false));
	const auto model = modelProvider->CreateAuthorReviewModel();
	ASSERT_TRUE(!!model);
}

TEST_F(AuthorReviewModelTest, HasCollectionStub)
{
	CollectionTest collection;
	EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::SHOW_REMOVED_BOOKS_KEY }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).WillOnce(testing::Return(true));
	EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).WillOnce(testing::ReturnRef(collection));
	const auto model = modelProvider->CreateAuthorReviewModel();
	ASSERT_TRUE(!!model);
}

TEST_F(AuthorReviewModelTest, SetData)
{
	EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::SHOW_REMOVED_BOOKS_KEY }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_CollectionProvider, ActiveCollectionExists).WillOnce(testing::Return(false));
	const auto model = modelProvider->CreateAuthorReviewModel();
	ASSERT_TRUE(!!model);
	EXPECT_FALSE(model->setData({}, {}, 0));

	EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
		task.task (*database)(0);
		return 0;
	});

	const auto tr = databaseWritable->CreateTransaction();
	tr->CreateCommand("insert into Reviews(BookID, Folder) values(?, '1.7z')")->Execute(collectionContent.bookId);
	tr->Commit();

	EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(nullptr));
	EXPECT_TRUE(model->setData({}, collectionContent.authorId, AuthorReviewModelRole::AuthorId));
}

} // namespace
