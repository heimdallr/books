#include <QAbstractItemModel>
#include <QAbstractProxyModel>

#include <gtest/gtest.h>

#include "database/interface/ITransaction.h"

#include "interface/logic/IModel.h"

#include "logic/di_logic.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

using Role = ILanguageModel::Role;

struct LanguageModelTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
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

	std::shared_ptr<ILanguageModel> languageModel;
	QAbstractItemModel*             filteredModel { nullptr };
	QAbstractItemModel*             model { nullptr };

	void CreateModel()
	{
		EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([&](auto&& task, int) {
			task.task (*database)(0);
			return 0;
		});

		languageModel = di.Resolve<ILanguageModel>();
		ASSERT_TRUE(!!languageModel);

		filteredModel = languageModel->GetModel();
		ASSERT_TRUE(!!filteredModel);

		const auto* proxyModel = dynamic_cast<QAbstractProxyModel*>(filteredModel);
		ASSERT_TRUE(proxyModel);

		model = proxyModel->sourceModel();
		ASSERT_TRUE(!!model);
	}
};

TEST_F(LanguageModelTest, Main)
{
	CreateModel();

	EXPECT_FALSE(model->parent({}).isValid());
	EXPECT_FALSE(model->index(-1, -1).isValid());
	EXPECT_TRUE(model->index(0, 0).isValid());

	EXPECT_EQ(model->columnCount(), 3);
	EXPECT_FALSE(model->headerData(0, Qt::Orientation::Vertical).isValid());
	EXPECT_FALSE(model->headerData(0, Qt::Orientation::Horizontal, Qt::UserRole).isValid());
	EXPECT_TRUE(model->headerData(0, Qt::Orientation::Horizontal).isValid());
	EXPECT_TRUE(model->headerData(1, Qt::Orientation::Horizontal).isValid());
	EXPECT_TRUE(model->headerData(2, Qt::Orientation::Horizontal).isValid());
	EXPECT_FALSE(model->headerData(3, Qt::Orientation::Horizontal).isValid());

	EXPECT_EQ(model->rowCount(), 1);
	EXPECT_EQ(model->rowCount(model->index(0, 0)), 0);
}

TEST_F(LanguageModelTest, GetData)
{
	CreateModel();

	EXPECT_EQ(model->index(0, 0).data().toString(), "sq");
	EXPECT_EQ(model->index(0, 1).data().toInt(), 1);
	EXPECT_NO_THROW(std::ignore = model->index(0, 2).data());
	EXPECT_FALSE(model->index(0, 3).data().isValid());

	EXPECT_EQ(model->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
	EXPECT_FALSE(model->index(0, 1).data(Qt::CheckStateRole).isValid());

	EXPECT_FALSE(model->index(0, 0).data(Qt::UserRole).isValid());
}

TEST_F(LanguageModelTest, Checked)
{
	CreateModel();

	const auto index = model->index(0, 0);
	EXPECT_TRUE(index.isValid());
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
	EXPECT_TRUE(model->data({}, Role::SelectedList).toStringList().isEmpty());

	EXPECT_TRUE(model->setData(index, QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_FALSE(model->setData(index, QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_EQ(model->data({}, Role::SelectedList).toStringList(), QStringList { "sq" });

	EXPECT_TRUE(model->setData({}, {}, Role::UncheckAll));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
	EXPECT_FALSE(model->setData({}, {}, Role::UncheckAll));

	EXPECT_TRUE(model->setData({}, {}, Role::CheckAll));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_FALSE(model->setData({}, {}, Role::CheckAll));

	EXPECT_TRUE(model->setData({}, {}, Role::RevertChecks));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);

	EXPECT_TRUE(model->setData({}, {}, Role::RevertChecks));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_TRUE(model->setData({}, QStringList { }, Role::SelectedList));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);

	EXPECT_TRUE(model->setData({}, QStringList { "sq" }, Role::SelectedList));
	EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);

	EXPECT_TRUE(model->setData(index, QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
	EXPECT_FALSE(model->setData(index, QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
}

TEST_F(LanguageModelTest, UnknownLanguage)
{
	const auto db = CreateDatabase<DB::IDatabaseWritable>();
	const auto tr = db->CreateTransaction();
	tr->CreateCommand("update Books set Lang = 'zzz'")->Execute();
	tr->Commit();

	CreateModel();
	EXPECT_EQ(model->index(0, 0).data().toString(), "zzz");
	EXPECT_EQ(model->index(0, 1).data().toInt(), 1);
	EXPECT_FALSE(model->index(0, 2).data().isValid());
}

TEST_F(LanguageModelTest, Flags)
{
	CreateModel();
	EXPECT_TRUE(model->flags(model->index(0, 0)) & Qt::ItemIsUserCheckable);
	EXPECT_FALSE(model->flags(model->index(0, 1)) & Qt::ItemIsUserCheckable);
}

} // namespace
