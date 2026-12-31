#include <QAbstractItemModel>
#include <QAbstractProxyModel>

#include <mock/database/MockQuery.h>

#include <gtest/gtest.h>

#include "interface/logic/IModel.h"

#include "logic/di_logic.h"
#include "mock/database/MockDatabase.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

#include "QtTypes.h"

namespace {

using namespace HomeCompa::DB::Test;

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

using Role = IGenreModel::Role;

struct GenreModelTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X)   \
	X(DatabaseProvider)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

	std::unique_ptr<DB::IDatabase> database { CreateDatabase<DB::IDatabase>() };

	std::shared_ptr<IGenreModel> genreModel;
	QAbstractItemModel*          filteredModel { nullptr };
	QAbstractItemModel*          model { nullptr };

	void CreateModel()
	{
		EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([&](auto&& task, int) {
			task.task (*database)(0);
			return 0;
		});

		genreModel = di.Resolve<IGenreModel>();
		ASSERT_TRUE(!!genreModel);

		filteredModel = genreModel->GetModel();
		ASSERT_TRUE(!!filteredModel);

		const auto* proxyModel = dynamic_cast<QAbstractProxyModel*>(filteredModel);
		ASSERT_TRUE(proxyModel);

		model = proxyModel->sourceModel();
		ASSERT_TRUE(!!model);
	}
};

TEST_F(GenreModelTest, Main)
{
	ASSERT_NO_THROW(CreateModel());

	EXPECT_FALSE(model->parent({}).isValid());
	EXPECT_FALSE(model->index(-1, -1, {}).isValid());
	EXPECT_GT(model->rowCount(), 0);
	const auto topGenreIndex = model->index(0, 0);
	EXPECT_TRUE(topGenreIndex.isValid());
	EXPECT_FALSE(model->parent(topGenreIndex).isValid());
	EXPECT_GT(model->rowCount(topGenreIndex), 0);
	const auto genreIndex = model->index(0, 0, topGenreIndex);
	EXPECT_TRUE(genreIndex.isValid());
	EXPECT_EQ(genreIndex.parent(), topGenreIndex);
	EXPECT_EQ(model->rowCount(genreIndex), 0);
	EXPECT_FALSE(model->index(0, 0, genreIndex).isValid());
}

TEST_F(GenreModelTest, Checked)
{
	ASSERT_NO_THROW(CreateModel());

	const auto genreIndex = model->index(0, 0, model->index(0, 0));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
	const auto code = genreIndex.data(Role::Code).toString();

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::unordered_set { code }), Role::CheckAll));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_TRUE(model->setData({}, {}, Role::UncheckAll));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);

	EXPECT_TRUE(model->setData({}, {}, Role::RevertChecks));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_EQ(model->data({}, Role::SelectedList).toStringList(), QStringList { code });
	EXPECT_EQ(filteredModel->data({}, Role::SelectedList).toStringList(), QStringList { code });

	EXPECT_TRUE(model->setData(genreIndex, QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);

	EXPECT_TRUE(filteredModel->setData(filteredModel->index(0, 0, filteredModel->index(0, 0)), QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_EQ(filteredModel->index(0, 0, filteredModel->index(0, 0)).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_EQ(filteredModel->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_TRUE(filteredModel->setData(filteredModel->index(0, 0), QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
}

TEST_F(GenreModelTest, PreCheck)
{
	auto query = std::make_unique<testing::StrictMock<MockQuery>>();
	EXPECT_CALL(*query, Execute).WillOnce(testing::Return(true));
	EXPECT_CALL(*query, Eof).WillOnce(testing::Return(false)).WillOnce(testing::Return(false)).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_CALL(*query, Next).Times(testing::AnyNumber());
	EXPECT_CALL(*query, GetRawString(0)).WillOnce(testing::Return("rootCode")).WillOnce(testing::Return("item1Code")).WillOnce(testing::Return("item2Code"));
	EXPECT_CALL(*query, GetRawString(1)).WillOnce(testing::Return("rootFb2Code")).WillOnce(testing::Return("item1Fb2Code")).WillOnce(testing::Return("item2Fb2Code"));
	EXPECT_CALL(*query, GetRawString(2)).WillOnce(testing::Return(nullptr)).WillOnce(testing::Return("rootCode")).WillOnce(testing::Return("rootCode"));
	EXPECT_CALL(*query, GetQString(4)).WillOnce(testing::Return("rootTitle")).WillOnce(testing::Return("item1Title")).WillOnce(testing::Return("item2Title"));
	EXPECT_CALL(*query, GetInt(5)).WillOnce(testing::Return(0)).WillOnce(testing::Return(42)).WillOnce(testing::Return(17));
	EXPECT_CALL(*query, GetInt(6)).WillOnce(testing::Return(0)).WillOnce(testing::Return(0)).WillOnce(testing::Return(1));
	EXPECT_CALL(*query, GetInt(7)).WillOnce(testing::Return(0)).WillOnce(testing::Return(1)).WillOnce(testing::Return(0));

	testing::StrictMock<MockDatabase> db;
	EXPECT_CALL(db, CreateQuery).WillOnce(testing::Return(std::move(query)));

	std::function<void(size_t)> functor;
	EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([&](auto&& task, int) {
		functor = task.task(db);
		return 0;
	});
	genreModel = di.Resolve<IGenreModel>();
	ASSERT_TRUE(!!genreModel);
	model = genreModel->GetModel();
	ASSERT_TRUE(!!model);

	model->setData({}, QStringList { "item1Code" }, Role::SelectedList);
	functor(0);

	const auto genreIndex = model->index(0, 0, model->index(0, 0));
	EXPECT_EQ(genreIndex.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_EQ(model->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::PartiallyChecked);

	EXPECT_TRUE(model->setData({}, {}, Role::RevertChecks));
	EXPECT_EQ(model->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::PartiallyChecked);

	EXPECT_TRUE(model->setData(genreIndex, QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_EQ(model->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_TRUE(model->setData({}, {}, Role::UncheckAll));
	EXPECT_EQ(model->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);

	EXPECT_EQ(model->rowCount(), 1);
	EXPECT_EQ(model->rowCount(model->index(0, 0)), 2);
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::unordered_set<QString> { "item1Code" }), Role::VisibleGenreCodes));
	EXPECT_EQ(model->rowCount(), 1);
	EXPECT_EQ(model->rowCount(model->index(0, 0)), 1);
}

TEST_F(GenreModelTest, GetData)
{
	ASSERT_NO_THROW(CreateModel());

	const auto parentIndex = model->index(0, 0);
	ASSERT_TRUE(parentIndex.isValid());
	const auto genreIndex = model->index(0, 0, parentIndex);
	ASSERT_TRUE(genreIndex.isValid());
	ASSERT_FALSE(model->index(0, 0, genreIndex).isValid());

	EXPECT_EQ(parentIndex.data(), filteredModel->index(0, 0).data());
	EXPECT_FALSE(genreIndex.data().toString().isEmpty());

	EXPECT_TRUE(parentIndex.data(Role::ChildrenCodes).toStringList().contains(genreIndex.data(Role::Code).toString()));

	EXPECT_FALSE(genreIndex.data(Qt::AccessibleDescriptionRole).isValid());
}

TEST_F(GenreModelTest, Flags)
{
	ASSERT_NO_THROW(CreateModel());

	EXPECT_TRUE(model->flags({}) & Qt::ItemIsUserCheckable);
	EXPECT_TRUE(model->flags(model->index(0, 0)) & Qt::ItemIsUserCheckable);
	EXPECT_TRUE(model->flags(model->index(0, 0, model->index(0, 0))) & Qt::ItemIsUserCheckable);
}

TEST_F(GenreModelTest, Visible)
{
	ASSERT_NO_THROW(CreateModel());
	EXPECT_TRUE(filteredModel->setData({}, QVariant::fromValue(std::unordered_set<QString> { "fake_genre_code" }), Role::VisibleGenreCodes));
	EXPECT_EQ(filteredModel->rowCount(), 0);
}

} // namespace
