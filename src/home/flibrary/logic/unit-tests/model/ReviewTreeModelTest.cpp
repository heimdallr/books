#include <QAbstractProxyModel>

#include <gtest/gtest.h>

#include "interface/constants/ModelRole.h"
#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IModelProvider.h"

#include "logic/di_logic.h"
#include "mock/logic/MockTreeViewController.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct ReviewTreeModelTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	testing::StrictMock<MockTreeViewController> treeViewController;

	std::shared_ptr<const IDataItemFactory> factory;
	std::shared_ptr<IModelProvider>         modelProvider;

	std::shared_ptr<QAbstractItemModel> abstractFilteredModel;

	QAbstractItemModel* model { nullptr };

	void SetUp() override
	{
		factory = di.Resolve<IDataItemFactory>();
		ASSERT_TRUE(!!factory);

		modelProvider = di.Resolve<IModelProvider>();
		ASSERT_TRUE(!!modelProvider);

		EXPECT_CALL(treeViewController, DoRegisterObserver);
		treeViewController.RegisterObserver(modelProvider.get());
		treeViewController.Perform(&ITreeViewController::IObserver::OnModeChanged, static_cast<int>(NavigationMode::Reviews));
	}

	void TearDown() override
	{
		EXPECT_CALL(treeViewController, DoUnregisterObserver);
		treeViewController.UnregisterObserver(modelProvider.get());
	}

	void CreateModel(IDataItem::Ptr root)
	{
		abstractFilteredModel = modelProvider->CreateBookTreeModel(std::move(root));
		ASSERT_TRUE(!!abstractFilteredModel);

		const auto* filteredModel = dynamic_cast<const QAbstractProxyModel*>(abstractFilteredModel.get());
		ASSERT_TRUE(!!filteredModel);

		const auto* abstractSortFilterProxyModel = filteredModel->sourceModel();
		ASSERT_TRUE(!!abstractSortFilterProxyModel);

		const auto* sortFilterProxyModel = dynamic_cast<const QAbstractProxyModel*>(abstractSortFilterProxyModel);
		ASSERT_TRUE(!!sortFilterProxyModel);

		model = sortFilterProxyModel->sourceModel();
		ASSERT_TRUE(model);
	}
};

TEST_F(ReviewTreeModelTest, HeaderData)
{
	auto       root        = factory->CreateBookItem();
	const auto columnCount = root->GetColumnCount();
	for (int i = 0; i < columnCount; ++i)
		root->SetData(QString::number(i), i);
	CreateModel(std::move(root));

	EXPECT_EQ(model->columnCount(), 0);
	EXPECT_FALSE(model->headerData(0, Qt::Vertical).isValid());

	EXPECT_EQ(model->headerData(0, Qt::Horizontal).toString(), "0");
	EXPECT_EQ(model->headerData(0, Qt::Horizontal, Role::HeaderName).toString(), "0");
	EXPECT_FALSE(model->headerData(0, Qt::Horizontal, Role::Id).isValid());

	const auto var = model->headerData(columnCount, Qt::Horizontal);
	EXPECT_TRUE(var.isValid());
	EXPECT_TRUE(var.toString().isEmpty());
}

TEST_F(ReviewTreeModelTest, IsTree)
{
	CreateModel(factory->CreateBookItem());
	EXPECT_TRUE(model->data({}, Role::IsTree).toBool());
	EXPECT_EQ(model->rowCount(), 0);
}

TEST_F(ReviewTreeModelTest, Data)
{
	auto       root           = factory->CreateBookItem();
	const auto navigationItem = root->AppendChild(factory->CreateNavigationItem());
	navigationItem->SetData("NavigationTitle", NavigationItem::Column::Title);
	auto       reviewItem     = navigationItem->AppendChild(factory->CreateReviewItem());
	reviewItem->SetData("ReviewComment", ReviewItem::Column::Comment);
	reviewItem->AppendChild(factory->CreateBookItem())->SetData("BookTitle", BookItem::Column::Title);
	reviewItem->SetId("42");
	CreateModel(std::move(root));

	const auto parentIndex = model->index(0, 0);
	ASSERT_TRUE(parentIndex.isValid());

	EXPECT_EQ(parentIndex.data(), "NavigationTitle");

	EXPECT_EQ(model->rowCount(parentIndex), 1);
	EXPECT_EQ(model->rowCount(model->index(0, 1, parentIndex)), 0);
	EXPECT_EQ(model->rowCount(), 1);
	EXPECT_EQ(model->columnCount(), static_cast<int>(BookItem::Column::Last) + static_cast<int>(ReviewItem::Column::Last) - 1);

	EXPECT_EQ(model->index(0, BookItem::Column::Title, parentIndex).data().toString(), "BookTitle");
	EXPECT_EQ(model->index(0, static_cast<int>(BookItem::Column::Last) + static_cast<int>(ReviewItem::Column::Comment) - 1, parentIndex).data().toString(), "ReviewComment");
	EXPECT_EQ(
		model->index(0, static_cast<int>(BookItem::Column::Last) + static_cast<int>(ReviewItem::Column::Comment) - 1, parentIndex).data(Role::Remap),
		static_cast<int>(BookItem::Column::Last) + static_cast<int>(ReviewItem::Column::Comment) - 1
	);
	EXPECT_EQ(model->index(0, static_cast<int>(BookItem::Column::Last) + static_cast<int>(ReviewItem::Column::Comment) - 1, parentIndex).data(Role::Id), "42");
}

} // namespace
