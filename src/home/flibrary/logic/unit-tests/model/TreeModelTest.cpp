#include <QAbstractProxyModel>

#include <gtest/gtest.h>

#include "interface/constants/ModelRole.h"
#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IModelProvider.h"

#include "logic/data/DataItem.h"
#include "logic/di_logic.h"
#include "unit-test-util/di.h"

#include "QtTypes.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct TreeModelTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	std::shared_ptr<const IDataItemFactory> factory;
	std::shared_ptr<const IModelProvider>   modelProvider;

	void SetUp() override
	{
		factory = di.Resolve<IDataItemFactory>();
		ASSERT_TRUE(!!factory);

		modelProvider = di.Resolve<IModelProvider>();
		ASSERT_TRUE(!!modelProvider);
	}

	[[nodiscard]] auto CreateNavigationItem(const QString& id) const
	{
		auto item = factory->CreateNavigationItem();
		item->SetId(id);
		item->SetData(QString("Title_%1").arg(id), NavigationItem::Column::Title);
		return item;
	}

	[[nodiscard]] auto CreateBookItem(const QString& id) const
	{
		auto item = factory->CreateBookItem();
		item->SetId(id);
		item->SetData(QString("Author_%1").arg(id), BookItem::Column::Author);
		item->SetData(QString("Title_%1").arg(id), BookItem::Column::Title);
		return item;
	}
};

TEST_F(TreeModelTest, CreateEmpty)
{
	const auto model = modelProvider->CreateTreeModel(factory->CreateNavigationItem());
	ASSERT_TRUE(!!model);

	EXPECT_EQ(model->rowCount(), 0);
	EXPECT_FALSE(model->index(0, 0).isValid());
	EXPECT_FALSE(model->parent({}).isValid());
	EXPECT_EQ(model->columnCount(), 1);

	EXPECT_TRUE(model->data({}, Role::IsTree).toBool());
}

TEST_F(TreeModelTest, Check)
{
	auto root = CreateNavigationItem("0");
	root->AppendChild(CreateNavigationItem("1"))->AppendChild(CreateBookItem("12"));
	const auto parent = root->AppendChild(CreateNavigationItem("2"));
	parent->AppendChild(CreateBookItem("42"));
	parent->AppendChild(CreateBookItem("100500"));

	const auto model = modelProvider->CreateTreeModel(std::move(root));
	ASSERT_TRUE(!!model);

	EXPECT_FALSE(model->setData({}, QVariant::fromValue(std::set<QString> { "17" }), Role::Check));
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::set<QString> { "42", "100551" }), Role::Check));
}

TEST_F(TreeModelTest, Source)
{
	const auto model = modelProvider->CreateTreeModel(CreateNavigationItem("0"));
	ASSERT_TRUE(!!model);

	const auto* proxy = dynamic_cast<const QAbstractProxyModel*>(model.get());
	ASSERT_TRUE(!!proxy);

	const auto* source = proxy->sourceModel();
	ASSERT_TRUE(!!source);

	const auto* proxy2 = dynamic_cast<const QAbstractProxyModel*>(source);
	ASSERT_TRUE(!!proxy2);

	auto* source2 = proxy2->sourceModel();
	ASSERT_TRUE(!!source2);

	EXPECT_FALSE(source2->index(100500, 42).isValid());
	EXPECT_FALSE(source2->parent({}).isValid());

	EXPECT_TRUE(source2->setData({}, 42, Role::ColumnCount));
	EXPECT_EQ(source2->columnCount(), 42);
}

} // namespace
