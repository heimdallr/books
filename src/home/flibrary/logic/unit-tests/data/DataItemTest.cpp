#include "logic/data/DataItem.h"

#include <gtest/gtest.h>

#include "interface/logic/IDataItem.h"
#include "interface/logic/IDataItemFactory.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Test;
using namespace HomeCompa::Flibrary;

template <typename... Ts>
struct TypeList
{
	using GTestTypes = testing::Types<Ts...>;
};

template <typename... Ts1, typename... Ts2>
constexpr auto operator+(TypeList<Ts1...>, TypeList<Ts2...>)
{
	return TypeList<Ts1..., Ts2...> {};
}

using DataItemTypes = typename decltype(
    TypeList<>{}
#define DATA_ITEM(NAME) + TypeList<NAME>{}
    DATA_ITEMS_X_MACRO
#undef DATA_ITEM
)::GTestTypes;

struct TestNameGenerator
{
	template <typename T>
	static constexpr std::string GetName(int)
	{
#define DATA_ITEM(NAME) if constexpr (std::is_same_v<T, NAME>) return #NAME;
		DATA_ITEMS_X_MACRO
#undef DATA_ITEM
	}
};

struct DataItemTestBase : testing::Test
{
	DI di { [this](Hypodermic::ContainerBuilder& builder, auto& container) {
		DiLogic(builder, container);
	} };

	std::shared_ptr<IDataItemFactory> factory;
	IDataItem::Ptr                    item;

	void SetUp() override
	{
		factory = di.Resolve<IDataItemFactory>();
		ASSERT_TRUE(!!factory);
	}
};

TEST_F(DataItemTestBase, BookItem)
{
	item = factory->Create<BookItem>();
	EXPECT_EQ(item->GetCheckState(), Qt::Unchecked);
	EXPECT_NO_THROW(item->SetCheckState(Qt::Checked));
	EXPECT_EQ(item->GetCheckState(), Qt::Checked);
	EXPECT_NO_THROW(item->SetCheckState(Qt::Unchecked));
	EXPECT_EQ(item->GetCheckState(), Qt::Unchecked);
}

TEST_F(DataItemTestBase, AuthorItem)
{
	{
		item = factory->Create<AuthorItem>();
		EXPECT_NO_THROW(item->Reduce());
		EXPECT_EQ(item->GetData(), "Author not specified");
	}

	{
		item = factory->Create<AuthorItem>();
		item->SetData("First Name", AuthorItem::Column::FirstName);
		item->SetData("Middle Name", AuthorItem::Column::MiddleName);
		EXPECT_NO_THROW(item->Reduce());
		EXPECT_EQ(item->GetData(), "First Name M.");
	}
}

template <typename T>
struct DataItemTest : DataItemTestBase
{
	void SetUp() override
	{
		DataItemTestBase::SetUp();
		item = factory->Create<T>();
		ASSERT_TRUE(!!item);
	}

	void TestChildren() const
	{
		EXPECT_EQ(item->GetParent(), nullptr);

		const auto& itemConstRef = *item;
		EXPECT_EQ(itemConstRef.GetParent(), nullptr);

		{
			auto child = factory->Create<T>();
			EXPECT_EQ(item->AppendChild(child).get(), child.get());
			EXPECT_EQ(item->GetChildCount(), 1);
		}
		{
			auto child = factory->Create<T>();
			EXPECT_EQ(item->AppendChild(child).get(), child.get());
			EXPECT_EQ(item->GetChildCount(), 2);
		}

		EXPECT_NO_THROW(item->RemoveChild(0));
		EXPECT_EQ(item->GetChildCount(), 1);

		IDataItem::Items items { factory->Create<T>(), factory->Create<T>(), factory->Create<T>() };
		for (auto&& [child, index] : std::views::zip(items, std::views::iota(0)))
			child->SetId(QString::number(index));

		EXPECT_NO_THROW(item->SetChildren(items));
		EXPECT_EQ(item->GetChildCount(), 3);
		EXPECT_EQ(items[0]->GetRow(), 0);
		EXPECT_EQ(items[1]->GetRow(), 1);
		EXPECT_EQ(items[2]->GetRow(), 2);

		EXPECT_EQ(item->GetChild(0).get(), items[0].get());
		{
			const auto child = item->FindChild([](const IDataItem& dataItem) {
				return dataItem.GetId() == "1";
			});
			EXPECT_EQ(child.get(), items[1].get());
		}
		{
			const auto child = item->FindChild([](const IDataItem& dataItem) {
				return dataItem.GetId() == "42";
			});
			EXPECT_FALSE(!!child);
		}

		EXPECT_NO_THROW(item->SortChildren([](const IDataItem& lhs, const IDataItem& rhs) {
			return lhs.GetId() > rhs.GetId();
		}));
		EXPECT_EQ(item->GetChild(0)->GetRow(), 2);
		EXPECT_EQ(item->GetChild(1)->GetRow(), 1);
		EXPECT_EQ(item->GetChild(2)->GetRow(), 0);

		item->GetChild(1)->AppendChild(factory->Create<T>())->SetId("42");

		std::set<QString> uniqueIds;
		item->Enumerate([&](const IDataItem& child) {
			uniqueIds.emplace(child.GetId());
			return child.GetId() != "42";
		});
		EXPECT_TRUE(std::ranges::equal(uniqueIds, std::set<QString> { QString {}, "1", "2", "42" }));

		EXPECT_NO_THROW(item->RemoveChild());
		EXPECT_EQ(item->GetChildCount(), 2);

		EXPECT_NO_THROW(item->RemoveAllChildren());
		EXPECT_EQ(item->GetChildCount(), 0);

		EXPECT_NO_THROW(item->Reduce());
	}

	void TestFlags() const
	{
		EXPECT_NO_THROW(item->SetFlags(IDataItem::Flags::None));
		EXPECT_EQ(item->GetFlags(), IDataItem::Flags::None);
		EXPECT_NO_THROW(item->SetFlags(IDataItem::Flags::Filtered));
		EXPECT_EQ(item->GetFlags(), IDataItem::Flags::Filtered);
		EXPECT_NO_THROW(item->SetFlags(IDataItem::Flags::BooksFiltered));
		EXPECT_EQ(item->GetFlags(), IDataItem::Flags::BooksFiltered);
		EXPECT_NO_THROW(item->SetFlags(IDataItem::Flags::Multiple));
		EXPECT_EQ(item->GetFlags(), IDataItem::Flags::Multiple);
	}

	void TestData() const
	{
		EXPECT_NO_THROW(item->SetData("ItemTitle"));
		EXPECT_EQ(item->GetData(), "ItemTitle");
		EXPECT_EQ(item->GetRawData(), "ItemTitle");
	}

	void TestClone() const
	{
		const auto clone = item->Clone();
		EXPECT_NE(item.get(), clone.get());
	}

	void TestRemoved() const
	{
		EXPECT_FALSE(item->IsRemoved());
		item->SetRemoved(true);
		EXPECT_TRUE(item->IsRemoved());
		item->SetRemoved(false);
		EXPECT_FALSE(item->IsRemoved());
	}

	void TestColumn() const
	{
		EXPECT_EQ(item->RemapColumn(0), 0);
		using Column = typename T::Column;
		EXPECT_EQ(item->GetColumnCount(), Column::Last);
	}
};

template <>
struct DataItemTest<DataItem> : DataItemTestBase
{
	static void TestChildren()
	{
		SUCCEED();
	}

	static void TestFlags()
	{
		SUCCEED();
	}

	static void TestData()
	{
		SUCCEED();
	}

	static void TestClone()
	{
		SUCCEED();
	}

	static void TestRemoved()
	{
		SUCCEED();
	}

	static void TestColumn()
	{
		SUCCEED();
	}
};

TYPED_TEST_SUITE(DataItemTest, DataItemTypes, TestNameGenerator);

TYPED_TEST(DataItemTest, Children)
{
	this->TestChildren();
}

TYPED_TEST(DataItemTest, Flags)
{
	this->TestFlags();
}

TYPED_TEST(DataItemTest, Data)
{
	this->TestData();
}

TYPED_TEST(DataItemTest, Clone)
{
	this->TestClone();
}

TYPED_TEST(DataItemTest, Removed)
{
	this->TestRemoved();
}

TYPED_TEST(DataItemTest, Columns)
{
	this->TestColumn();
}

} // namespace
