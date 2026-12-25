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

struct ListModelTest : testing::Test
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

	[[maybe_unused]] auto CreateBookItem(const QString& id) const
	{
		auto item = factory->CreateBookItem();
		item->SetId(id);
		item->SetData(QString("Author_%1").arg(id), BookItem::Column::Author);
		item->SetData(QString("Title_%1").arg(id), BookItem::Column::Title);
		return item;
	}
};

TEST_F(ListModelTest, CreateEmpty)
{
	const auto model = modelProvider->CreateListModel(factory->CreateNavigationItem());
	ASSERT_TRUE(!!model);

	EXPECT_EQ(model->rowCount(), 0);
	EXPECT_FALSE(model->index(0, 0).isValid());
	EXPECT_FALSE(model->parent({}).isValid());
	EXPECT_EQ(model->columnCount(), 0);
	EXPECT_TRUE(model->setData({}, 42, Role::ColumnCount));
	EXPECT_EQ(model->columnCount(), 42);
	EXPECT_TRUE(model->setData({}, 4, Role::ColumnCount));
	EXPECT_EQ(model->columnCount(), 4);
	EXPECT_FALSE(model->setData({}, 4, Role::ColumnCount));
	EXPECT_EQ(model->columnCount(), 4);
}

TEST_F(ListModelTest, CreateNavigation)
{
	auto root = factory->CreateNavigationItem();
	root->AppendChild(CreateNavigationItem("42"));
	root->AppendChild(CreateNavigationItem("100500"));
	const auto model = modelProvider->CreateListModel(std::move(root));
	ASSERT_TRUE(!!model);

	EXPECT_EQ(model->rowCount(), 2);
	EXPECT_EQ(model->columnCount(), NavigationItem::Column::Last);

	EXPECT_FALSE(model->data({}, Role::IsTree).toBool());

	{
		const auto index = model->index(0, 0);
		EXPECT_TRUE(index.isValid());
		EXPECT_FALSE(model->parent(index).isValid());
		EXPECT_EQ(index.data(Role::Id), 42);
		EXPECT_EQ(index.data(), "Title_42");
		EXPECT_EQ(model->columnCount(index), 0);
	}
	{
		const auto index = model->index(1, 0);
		EXPECT_TRUE(index.isValid());
		EXPECT_FALSE(model->parent(index).isValid());
		EXPECT_EQ(index.data(Role::Id), 100500);
		EXPECT_EQ(index.data(), "Title_100500");
		EXPECT_EQ(model->columnCount(index), 0);
	}

	EXPECT_TRUE(model->removeRow(0));
	EXPECT_EQ(model->rowCount(), 1);
}

TEST_F(ListModelTest, CreateBooks)
{
	auto       root       = factory->CreateNavigationItem();
	const auto item42     = root->AppendChild(CreateBookItem("42"));
	const auto item100500 = root->AppendChild(CreateBookItem("100500"));
	const auto model      = modelProvider->CreateListModel(std::move(root));
	ASSERT_TRUE(!!model);

	EXPECT_EQ(model->rowCount(), 2);
	EXPECT_EQ(model->columnCount(), BookItem::Column::Last);

	EXPECT_FALSE(model->data({}, Role::IsTree).toBool());

	{
		const auto index = model->index(0, 0);
		EXPECT_TRUE(index.isValid());
		EXPECT_FALSE(model->parent(index).isValid());
		EXPECT_EQ(index.data(Role::Id), 42);
		EXPECT_EQ(index.data(Role::Author), "Author_42");
		EXPECT_EQ(index.data(Role::Title), "Title_42");
		EXPECT_EQ(model->columnCount(index), 0);
	}
	{
		const auto index = model->index(1, 0);
		EXPECT_TRUE(index.isValid());
		EXPECT_FALSE(model->parent(index).isValid());
		EXPECT_EQ(index.data(Role::Id), 100500);
		EXPECT_EQ(index.data(Role::Author), "Author_100500");
		EXPECT_EQ(index.data(Role::Title), "Title_100500");
		EXPECT_EQ(model->columnCount(index), 0);
	}

	EXPECT_EQ(item42->To<BookItem>()->checkState, Qt::Unchecked);
	EXPECT_EQ(item100500->To<BookItem>()->checkState, Qt::Unchecked);

	EXPECT_FALSE(model->setData({}, QVariant::fromValue(std::set<QString> { "17" }), Role::Check));

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::set<QString> { "42", "100551" }), Role::Check));
	EXPECT_EQ(item42->To<BookItem>()->checkState, Qt::Checked);
	EXPECT_EQ(item100500->To<BookItem>()->checkState, Qt::Unchecked);

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::set<QString> { "42", "100500", "100551" }), Role::Uncheck));
	EXPECT_EQ(item42->To<BookItem>()->checkState, Qt::Unchecked);
	EXPECT_EQ(item100500->To<BookItem>()->checkState, Qt::Unchecked);
}

} // namespace
