#include <gtest/gtest.h>

#include "interface/constants/ModelRole.h"
#include "interface/logic/IDataItemFactory.h"

#include "logic/di_logic.h"
#include "mock/logic/MockFilterController.h"
#include "unit-test-util/di.h"

#include "QtTypes.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct FilterTreeModelTest : testing::Test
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
			root = itemFactory->CreateNavigationItem();

		const auto modelProvider = di.Resolve<IModelProvider>();
		ASSERT_TRUE(!!modelProvider);

		model = modelProvider->CreateFilterTreeModel(std::move(root));
	}
};

TEST_F(FilterTreeModelTest, Empty)
{
	CreateModel();
	const auto flags = model->flags({});
	EXPECT_FALSE(flags & Qt::ItemFlag::ItemIsUserCheckable);
	EXPECT_FALSE(flags & Qt::ItemFlag::ItemIsEditable);
}

TEST_F(FilterTreeModelTest, Flags)
{
	auto root = itemFactory->CreateNavigationItem();
	root->AppendChild(itemFactory->CreateNavigationItem());
	CreateModel(std::move(root));

	const auto flags0 = model->flags(model->index(0, 0));
	EXPECT_FALSE(flags0 & Qt::ItemFlag::ItemIsUserCheckable);
	EXPECT_FALSE(flags0 & Qt::ItemFlag::ItemIsEditable);

	const auto flags1 = model->flags(model->index(0, 1));
	EXPECT_TRUE(flags1 & Qt::ItemFlag::ItemIsUserCheckable);
	EXPECT_TRUE(flags1 & Qt::ItemFlag::ItemIsEditable);
}

TEST_F(FilterTreeModelTest, IsChecked)
{
	auto root = itemFactory->CreateNavigationItem();
	root->AppendChild(itemFactory->CreateNavigationItem())->AppendChild(itemFactory->CreateNavigationItem());
	CreateModel(std::move(root));
	EXPECT_FALSE(model->index(0, 1).data(Qt::CheckStateRole).isValid());
	EXPECT_EQ(model->index(0, 1, model->index(0, 0)).data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
}

TEST_F(FilterTreeModelTest, HideFilteredCallback)
{
	auto root = itemFactory->CreateNavigationItem();
	root->AppendChild(itemFactory->CreateNavigationItem())->AppendChild(itemFactory->CreateNavigationItem())->SetId("3");
	CreateModel(std::move(root));
	EXPECT_CALL(*m_FilterController, SetFlags);
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::unordered_set<QString> { "3", "42" }), Role::HideFilteredCallback));
}

} // namespace
