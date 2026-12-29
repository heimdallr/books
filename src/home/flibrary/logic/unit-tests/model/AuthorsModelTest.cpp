#include <QAbstractItemModel>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IModelProvider.h"

#include "logic/di_logic.h"
#include "mock/logic/MockAuthorAnnotationController.h"
#include "unit-test-util/di.h"

#include "Constant.h"
#include "QtTypes.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct AuthorsModelTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X)   \
	X(AuthorAnnotationController)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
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

	std::shared_ptr<QAbstractItemModel> CreateModel() const
	{
		EXPECT_CALL(*m_AuthorAnnotationController, IsReady).WillOnce(testing::Return(false)).WillRepeatedly(testing::Return(true));
		EXPECT_CALL(*m_AuthorAnnotationController, DoRegisterObserver);
		auto root = factory->CreateNavigationItem();
		root->AppendChild(factory->CreateNavigationItem());
		root->AppendChild(factory->CreateNavigationItem());
		return modelProvider->CreateAuthorsListModel(std::move(root));
	}
};

TEST_F(AuthorsModelTest, ColumnCount0)
{
	EXPECT_CALL(*m_AuthorAnnotationController, IsReady).Times(2).WillRepeatedly(testing::Return(false));
	EXPECT_CALL(*m_AuthorAnnotationController, DoRegisterObserver);
	const auto model = modelProvider->CreateAuthorsListModel(factory->CreateNavigationItem());
	EXPECT_EQ(model->columnCount(), 1);
}

TEST_F(AuthorsModelTest, ColumnCount1)
{
	EXPECT_CALL(*m_AuthorAnnotationController, IsReady).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_AuthorAnnotationController, DoRegisterObserver);
	const auto model = modelProvider->CreateAuthorsListModel(factory->CreateNavigationItem());
	EXPECT_EQ(model->columnCount(), 2);
}

TEST_F(AuthorsModelTest, OnReadyChanged0)
{
	EXPECT_CALL(*m_AuthorAnnotationController, IsReady).Times(2).WillRepeatedly(testing::Return(false));
	EXPECT_CALL(*m_AuthorAnnotationController, DoRegisterObserver);
	const auto model = modelProvider->CreateAuthorsListModel(factory->CreateNavigationItem());
	m_AuthorAnnotationController->Perform(&IAuthorAnnotationController::IObserver::OnReadyChanged);
}

TEST_F(AuthorsModelTest, OnReadyChanged1)
{
	EXPECT_CALL(*m_AuthorAnnotationController, IsReady).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_AuthorAnnotationController, DoRegisterObserver);
	const auto model = modelProvider->CreateAuthorsListModel(factory->CreateNavigationItem());
	m_AuthorAnnotationController->Perform(&IAuthorAnnotationController::IObserver::OnReadyChanged);
}

TEST_F(AuthorsModelTest, OnReadyChanged2)
{
	[[maybe_unused]] const auto model = CreateModel();
	m_AuthorAnnotationController->Perform(&IAuthorAnnotationController::IObserver::OnReadyChanged);
	EXPECT_EQ(model->columnCount(model->index(0, 0)), 0);
}

TEST_F(AuthorsModelTest, Data)
{
	[[maybe_unused]] const auto model = CreateModel();

	EXPECT_CALL(*m_AuthorAnnotationController, CheckAuthor).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_FALSE(model->index(0, 1).data().isValid());
	EXPECT_EQ(model->index(0, 1).data().toString(), Global::INFO);

	EXPECT_CALL(*m_AuthorAnnotationController, GetInfo).WillOnce(testing::Return(QString { "author info" }));
	EXPECT_EQ(model->index(0, 1).data(Qt::ToolTipRole).toString(), "author info");

	EXPECT_EQ(model->index(0, 1).data(Qt::TextAlignmentRole).value<Qt::AlignmentFlag>(), Qt::AlignRight);
	EXPECT_FALSE(model->index(0, 1).data(Qt::AccessibleDescriptionRole).isValid());
}

} // namespace
