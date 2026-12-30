#include <gtest/gtest.h>

#include "interface/constants/ModelRole.h"
#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IModelProvider.h"

#include "logic/data/DataItem.h"
#include "logic/di_logic.h"
#include "mock/logic/MockFilterController.h"
#include "unit-test-util/di.h"

#include "QtTypes.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct FilterListModelTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
	X(FilterController)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

	std::shared_ptr<const IDataItemFactory> itemFactory;

	std::shared_ptr<QAbstractItemModel> model;

	void SetUp() override
	{
		itemFactory = di.Resolve<IDataItemFactory>();
		ASSERT_TRUE(!!itemFactory);
	}

	void CreateModel(IDataItem::Ptr root = {})
	{
		if (!root)
			root = CreateRoot();

		const auto modelProvider = di.Resolve<IModelProvider>();
		ASSERT_TRUE(!!modelProvider);

		model = modelProvider->CreateFilterListModel(std::move(root));
	}

	IDataItem::Ptr CreateRoot(const size_t itemCount = 0) const
	{
		auto root = itemFactory->CreateNavigationItem();

		for (size_t i = 0; i < itemCount; ++i)
		{
			const auto& child = root->AppendChild(itemFactory->CreateNavigationItem());
			child->SetId(QString::number(i));
			child->SetData(QString("Title_%1").arg(i), NavigationItem::Column::Title);
		}

		return root;
	}
};

TEST_F(FilterListModelTest, Empty)
{
	CreateModel();
	EXPECT_EQ(model->rowCount(), 0);
	EXPECT_EQ(model->columnCount(), 3);
	EXPECT_FALSE(model->headerData(0, Qt::Vertical).isValid());
	EXPECT_FALSE(model->headerData(0, Qt::Horizontal, Qt::UserRole).isValid());
	EXPECT_TRUE(model->headerData(0, Qt::Horizontal).isValid());
	EXPECT_TRUE(model->headerData(1, Qt::Horizontal).isValid());
	EXPECT_TRUE(model->headerData(2, Qt::Horizontal).isValid());
	EXPECT_FALSE(model->data({}, Role::IsTree).toBool());
}

TEST_F(FilterListModelTest, Flags)
{
	CreateModel(CreateRoot(5));
	EXPECT_EQ(model->rowCount(), 5);

	const auto flags = model->flags({});
	EXPECT_FALSE(flags & Qt::ItemFlag::ItemIsUserCheckable);
	EXPECT_FALSE(flags & Qt::ItemFlag::ItemIsEditable);

	const auto flags0 = model->flags(model->index(0, 0));
	EXPECT_FALSE(flags0 & Qt::ItemFlag::ItemIsUserCheckable);
	EXPECT_FALSE(flags0 & Qt::ItemFlag::ItemIsEditable);

	const auto flags1 = model->flags(model->index(0, 1));
	EXPECT_TRUE(flags1 & Qt::ItemFlag::ItemIsUserCheckable);
	EXPECT_TRUE(flags1 & Qt::ItemFlag::ItemIsEditable);
}

TEST_F(FilterListModelTest, GetData)
{
	CreateModel(CreateRoot(42));
	EXPECT_EQ(model->rowCount(), 42);

	EXPECT_EQ(model->index(17, 0).data(), "Title_17");
	EXPECT_FALSE(model->index(17, 1).data().isValid());
}

TEST_F(FilterListModelTest, IsChecked)
{
	const auto root = CreateRoot(17);
	CreateModel(root);
	EXPECT_EQ(model->rowCount(), 17);

	const auto child = root->GetChild(4);

	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::None);
	EXPECT_FALSE(model->index(4, 0).data(Role::CheckState).isValid());
	EXPECT_EQ(model->index(4, 1).data(Role::CheckState).value<Qt::CheckState>(), Qt::Unchecked);
	EXPECT_EQ(model->index(4, 2).data(Role::CheckState).value<Qt::CheckState>(), Qt::Unchecked);

	child->SetFlags(IDataItem::Flags::Filtered);
	EXPECT_FALSE(model->index(4, 0).data(Role::CheckState).isValid());
	EXPECT_EQ(model->index(4, 1).data(Role::CheckState).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_EQ(model->index(4, 2).data(Role::CheckState).value<Qt::CheckState>(), Qt::Unchecked);

	child->SetFlags(IDataItem::Flags::BooksFiltered);
	EXPECT_FALSE(model->index(4, 0).data(Role::CheckState).isValid());
	EXPECT_EQ(model->index(4, 1).data(Role::CheckState).value<Qt::CheckState>(), Qt::Unchecked);
	EXPECT_EQ(model->index(4, 2).data(Role::CheckState).value<Qt::CheckState>(), Qt::Checked);

	child->SetFlags(IDataItem::Flags::Filtered | IDataItem::Flags::BooksFiltered);
	EXPECT_FALSE(model->index(4, 0).data(Role::CheckState).isValid());
	EXPECT_EQ(model->index(4, 1).data(Role::CheckState).value<Qt::CheckState>(), Qt::Checked);
	EXPECT_EQ(model->index(4, 2).data(Role::CheckState).value<Qt::CheckState>(), Qt::Checked);

	child->SetFlags(IDataItem::Flags::Multiple);
	EXPECT_FALSE(model->index(4, 0).data(Role::CheckState).isValid());
	EXPECT_EQ(model->index(4, 1).data(Role::CheckState).value<Qt::CheckState>(), Qt::Unchecked);
	EXPECT_EQ(model->index(4, 2).data(Role::CheckState).value<Qt::CheckState>(), Qt::Unchecked);
}

TEST_F(FilterListModelTest, SetDataInvalid)
{
	const auto root = CreateRoot(3);
	CreateModel(root);

	EXPECT_TRUE(model->setData({}, {}, Role::CheckableColumn));

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(NavigationMode::Series), Role::NavigationMode));
	EXPECT_FALSE(model->setData({}, QVariant::fromValue(NavigationMode::Series), Role::NavigationMode));

	auto filterControllerCallback = std::make_shared<testing::StrictMock<MockFilterControllerCallback>>();
	EXPECT_CALL(*filterControllerCallback, Ptr).WillOnce(testing::Return(std::weak_ptr<IFilterController::ICallback> { filterControllerCallback }));
	EXPECT_CALL(*m_FilterController, HideFiltered);
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(static_cast<IFilterController::ICallback*>(filterControllerCallback.get())), Role::HideFiltered));

	EXPECT_FALSE(model->setData({}, QVariant::fromValue(std::unordered_set<QString> { "3", "42" }), Role::HideFilteredCallback));

	EXPECT_CALL(*m_FilterController, SetFlags);
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::unordered_set<QString> { "2", "7" }), Role::HideFilteredCallback));
	EXPECT_EQ(root->GetChild(2)->GetFlags(), IDataItem::Flags::Filtered);
}

TEST_F(FilterListModelTest, SetData)
{
	const auto root = CreateRoot(117);
	CreateModel(root);

	EXPECT_TRUE(model->setData({}, QVariant::fromValue(NavigationMode::Languages), Role::NavigationMode));

	EXPECT_TRUE(model->setData(model->index(42, 0), {}));

	EXPECT_CALL(*m_FilterController, SetFlags(NavigationMode::Languages, QString { "42" }, IDataItem::Flags::Filtered));
	EXPECT_TRUE(model->setData(model->index(42, 0), QVariant::fromValue(IDataItem::Flags::Filtered), Role::Flags));
	EXPECT_FALSE(model->setData(model->index(42, 0), QVariant::fromValue(IDataItem::Flags::Filtered), Role::Flags));

	const auto child = root->GetChild(42);

	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::Filtered);

	EXPECT_CALL(*m_FilterController, SetFlags(NavigationMode::Languages, QString { "42" }, IDataItem::Flags::Filtered)).Times(2);
	EXPECT_TRUE(model->setData(model->index(42, 0), QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::Filtered);
	EXPECT_TRUE(model->setData(model->index(42, 0), QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::Filtered);

	EXPECT_CALL(*m_FilterController, SetFlags(NavigationMode::Languages, QString { "42" }, IDataItem::Flags::Filtered));
	EXPECT_TRUE(model->setData(model->index(42, 1), QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::Filtered);
	EXPECT_CALL(*m_FilterController, SetFlags(NavigationMode::Languages, QString { "42" }, IDataItem::Flags::None));
	EXPECT_TRUE(model->setData(model->index(42, 1), QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::None);

	EXPECT_CALL(*m_FilterController, SetFlags(NavigationMode::Languages, QString { "42" }, IDataItem::Flags::BooksFiltered));
	EXPECT_TRUE(model->setData(model->index(42, 2), QVariant::fromValue(Qt::Checked), Qt::CheckStateRole));
	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::BooksFiltered);
	EXPECT_CALL(*m_FilterController, SetFlags(NavigationMode::Languages, QString { "42" }, IDataItem::Flags::None));
	EXPECT_TRUE(model->setData(model->index(42, 2), QVariant::fromValue(Qt::Unchecked), Qt::CheckStateRole));
	EXPECT_EQ(child->GetFlags(), IDataItem::Flags::None);
}

} // namespace
