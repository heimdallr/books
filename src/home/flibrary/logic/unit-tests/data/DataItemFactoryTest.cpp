#include <gtest/gtest.h>

#include "interface/logic/IDataItemFactory.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Test;
using namespace HomeCompa::Flibrary;

struct DataItemFactoryTest : public ::testing::Test
{
	std::shared_ptr<const IDataItemFactory> dataItemFactory;

	DI di { [](auto& builder, auto& container) {
		DiLogic(builder, container);
	} };

	void SetUp() override
	{
		dataItemFactory = di.Resolve<const IDataItemFactory>();
		ASSERT_TRUE(!!dataItemFactory);
	}

	void Check(IDataItem::Ptr (IDataItemFactory::*invoker)(IDataItem*) const)
	{
		const auto dataItem = std::invoke(invoker, std::cref(*dataItemFactory), nullptr);
		ASSERT_TRUE(!!dataItem);
		EXPECT_EQ(dataItem->GetChildCount(), 0);
		EXPECT_TRUE(dataItem->GetId().isEmpty());
		EXPECT_TRUE(dataItem->GetData().isEmpty());
		EXPECT_TRUE(dataItem->GetRawData().isEmpty());
		const auto clone = dataItem->Clone();
		ASSERT_TRUE(!!clone);
	}
};

TEST_F(DataItemFactoryTest, Fail)
{
	EXPECT_DEBUG_DEATH(dataItemFactory->CreateDataItem(), "");
}

TEST_F(DataItemFactoryTest, BookItemRemapColumn)
{
	EXPECT_EQ(dataItemFactory->BookItemRemapColumn(0), 0);
}

#define DATA_ITEM(NAME) \
TEST_F(DataItemFactoryTest, NAME) { if constexpr (!std::is_same_v<NAME, DataItem>) {Check(&IDataItemFactory::Create##NAME);} }
DATA_ITEMS_X_MACRO
#undef DATA_ITEM

} // namespace
