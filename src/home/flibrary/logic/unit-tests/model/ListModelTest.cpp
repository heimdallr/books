#include <QAbstractProxyModel>
#include <QBrush>
#include <QColor>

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

	[[nodiscard]] auto CreateBookItem(const QString& id) const
	{
		auto item = factory->CreateBookItem();
		item->SetId(id);
		item->SetData(QString("Author_%1").arg(id), BookItem::Column::Author);
		item->SetData(QString("Title_%1").arg(id), BookItem::Column::Title);
		return item;
	}

	[[nodiscard]] auto CreateBookModel() const
	{
		std::pair<std::shared_ptr<QAbstractItemModel>, IDataItem::Items> result;

		auto root = factory->CreateNavigationItem();
		result.second.emplace_back(root->AppendChild(CreateBookItem("42")));
		result.second.emplace_back(root->AppendChild(CreateBookItem("100500")));
		result.first = modelProvider->CreateListModel(std::move(root));
		EXPECT_TRUE(!!result.first);

		EXPECT_EQ(result.first->rowCount(), 2);
		EXPECT_EQ(result.first->columnCount(), BookItem::Column::Last);

		return result;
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
	EXPECT_TRUE(model->setData({}, 43, Role::ColumnCount));
	EXPECT_EQ(model->columnCount(), 43);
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
		EXPECT_EQ(index.data(Role::Type).value<ItemType>(), ItemType::Navigation);
		EXPECT_EQ(index.data(Role::Id), 42);
		EXPECT_EQ(index.data(), "Title_42");
		EXPECT_EQ(model->columnCount(index), 0);
		EXPECT_NO_THROW(std::ignore = index.data(Role::NavigationMode));
	}
	{
		const auto index = model->index(1, 0);
		EXPECT_TRUE(index.isValid());
		EXPECT_FALSE(model->parent(index).isValid());
		EXPECT_EQ(index.data(Role::Id), 100500);
		EXPECT_EQ(index.data(), "Title_100500");
		EXPECT_EQ(model->columnCount(index), 0);
	}

	EXPECT_FALSE(model->headerData(0, Qt::Vertical).isValid());
	const auto headerNameVar = model->headerData(0, Qt::Horizontal, Role::HeaderName);
	EXPECT_TRUE(headerNameVar.isValid());
	EXPECT_TRUE(headerNameVar.toString().isEmpty());

	EXPECT_FALSE(model->removeRow(42));
	EXPECT_EQ(model->rowCount(), 2);

	EXPECT_TRUE(model->removeRow(0));
	EXPECT_EQ(model->rowCount(), 1);
}

TEST_F(ListModelTest, CreateBooks)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);

	EXPECT_EQ(items[0]->GetId(), "42");
	EXPECT_EQ(items[1]->GetId(), "100500");

	{
		const auto index = model->index(0, 0);
		EXPECT_TRUE(index.isValid());
		EXPECT_FALSE(model->parent(index).isValid());
		EXPECT_EQ(index.data(Role::Type).value<ItemType>(), ItemType::Books);
		EXPECT_EQ(index.data(Role::Id), 42);
		EXPECT_EQ(index.data(Role::Author), "Author_42");
		EXPECT_EQ(index.data(Role::Title), "Title_42");
		EXPECT_EQ(model->columnCount(index), 0);
		EXPECT_NO_THROW(std::ignore = index.data(Role::NavigationMode));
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
}

TEST_F(ListModelTest, IsTree)
{
	const auto [model, _] = CreateBookModel();
	ASSERT_TRUE(!!model);
	EXPECT_FALSE(model->data({}, Role::IsTree).toBool());
}

TEST_F(ListModelTest, Checked)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);

	EXPECT_EQ(items[0]->To<BookItem>()->checkState, Qt::Unchecked);
	EXPECT_EQ(items[1]->To<BookItem>()->checkState, Qt::Unchecked);

	EXPECT_FALSE(model->setData({}, QVariant::fromValue(std::set<QString> { "17" }), Role::Check));

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::set<QString> { "42", "100551" }), Role::Check));
	EXPECT_EQ(items[0]->To<BookItem>()->checkState, Qt::Checked);
	EXPECT_EQ(items[1]->To<BookItem>()->checkState, Qt::Unchecked);

	EXPECT_TRUE(model->setData({}, 0, Role::CheckableColumn));
	EXPECT_TRUE(model->flags(model->index(0, 0)) & Qt::ItemIsUserCheckable);
	EXPECT_EQ(model->index(0, 0).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_TRUE(model->setData({}, -1, Role::CheckableColumn));
	EXPECT_FALSE(model->flags(model->index(0, 0)) & Qt::ItemIsUserCheckable);
	EXPECT_FALSE(model->index(0, 0).data(Qt::CheckStateRole).isValid());

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::set<QString> { "42", "100500", "100551" }), Role::Uncheck));
	EXPECT_EQ(items[0]->To<BookItem>()->checkState, Qt::Unchecked);
	EXPECT_EQ(items[1]->To<BookItem>()->checkState, Qt::Unchecked);

	EXPECT_TRUE(model->setData(model->index(0, 0), Qt::Checked, Role::CheckState));
	EXPECT_EQ(items[0]->To<BookItem>()->checkState, Qt::Checked);
}

TEST_F(ListModelTest, LibRate)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);

	EXPECT_TRUE(model->index(0, 0).data(Role::LibRate).toString().isEmpty());
	items[0]->SetData("3", BookItem::Column::LibRate);
	EXPECT_EQ(model->index(0, 0).data(Role::LibRate).toInt(), 3);
	EXPECT_EQ(model->index(0, BookItem::Column::LibRate).data().toInt(), 3);
	EXPECT_NO_THROW(std::ignore = model->index(0, BookItem::Column::LibRate).data(Qt::ForegroundRole));
	EXPECT_FALSE(model->index(0, BookItem::Column::LibRate).data(Qt::DecorationRole).isValid());
}

TEST_F(ListModelTest, Flags)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);

	EXPECT_EQ(model->index(0, 0).data(Role::Flags).value<IDataItem::Flags>(), IDataItem::Flags::None);
	items[0]->SetFlags(IDataItem::Flags::Multiple);
	EXPECT_EQ(model->index(0, 0).data(Role::Flags).value<IDataItem::Flags>(), IDataItem::Flags::Multiple);

	EXPECT_TRUE(model->setData(model->index(0, 0), QVariant::fromValue(IDataItem::Flags::Filtered), Role::Flags));
	EXPECT_EQ(items[0]->GetFlags(), IDataItem::Flags::Filtered);
}

TEST_F(ListModelTest, IsRemoved)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);

	EXPECT_FALSE(model->index(0, 0).data(Role::IsRemoved).toBool());
	items[0]->SetRemoved(true);
	EXPECT_TRUE(model->index(0, 0).data(Role::IsRemoved).toBool());
}

TEST_F(ListModelTest, Remap)
{
	const auto [model, _] = CreateBookModel();
	ASSERT_TRUE(!!model);
	EXPECT_EQ(model->index(0, 0).data(Role::Remap).toInt(), 0);
}

TEST_F(ListModelTest, GetData)
{
	const auto [model, _] = CreateBookModel();
	ASSERT_TRUE(!!model);
	const auto check = [&](const int role) {
		EXPECT_NO_THROW(std::ignore = model->index(0, 0).data(role));
	};
#define BOOKS_COLUMN_ITEM(NAME) check(Role::NAME);
	BOOKS_COLUMN_ITEMS_X_MACRO
#undef BOOKS_COLUMN_ITEM
}

TEST_F(ListModelTest, SetData)
{
	const auto [model, _] = CreateBookModel();
	ASSERT_TRUE(!!model);
	const auto check = [&](const int role) {
		EXPECT_TRUE(model->setData(model->index(0, 0), "test_stub_value", role));
	};
#define BOOKS_COLUMN_ITEM(NAME) check(Role::NAME);
	BOOKS_COLUMN_ITEMS_X_MACRO
#undef BOOKS_COLUMN_ITEM
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, Qt::EditRole));
}

TEST_F(ListModelTest, SetForIds)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);
	EXPECT_TRUE(model->setData(
		{
	},
		QVariant::fromValue(SetForIdsArg { .ids = { 42, 117 }, .column = BookItem::Column::UserRate, .value = "5" }),
		Role::SetForIds
	));
	EXPECT_EQ(items[0]->GetData(BookItem::Column::UserRate), "5");
	EXPECT_TRUE(items[1]->GetData(BookItem::Column::UserRate).isEmpty());
}

TEST_F(ListModelTest, RemovedColors)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);

	ASSERT_TRUE(model->setData({}, QVariant::fromValue(QColor(Qt::magenta)), Role::RemovedItemBackgroundColor));
	ASSERT_TRUE(model->setData({}, QVariant::fromValue(QColor(Qt::cyan)), Role::RemovedItemForegroundColor));

	EXPECT_NO_THROW(items[0]->SetRemoved(true));
	ASSERT_EQ(model->index(0, 0).data(Qt::BackgroundRole).value<QColor>(), Qt::magenta);
	ASSERT_EQ(model->index(0, 0).data(Qt::ForegroundRole).value<QBrush>().color(), Qt::cyan);

	ASSERT_FALSE(model->index(1, 0).data(Qt::BackgroundRole).isValid());
	ASSERT_FALSE(model->index(1, 0).data(Qt::ForegroundRole).isValid());
}

TEST_F(ListModelTest, RemovedItemFont)
{
	const auto [model, items] = CreateBookModel();
	ASSERT_TRUE(!!model);
	const auto check = [&](const int role) {
		EXPECT_TRUE(model->setData({}, {}, role));
		EXPECT_TRUE(model->setData({}, 0, role));
	};
#define FONT_SETTING_SETTER_ITEM(NAME) check(Role::RemovedItemFont_##NAME);
	FONT_SETTING_SETTER_ITEMS_X_MACRO
#undef FONT_SETTING_SETTER_ITEM
}

TEST_F(ListModelTest, Source)
{
	const auto model = modelProvider->CreateListModel(CreateNavigationItem("0"));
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

	EXPECT_FALSE(source2->removeRow(42));
}

} // namespace
