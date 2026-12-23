#include <QEventLoop>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/constants/ImageModelRole.h"
#include "interface/logic/IImageViewerController.h"

#include "logic/di_logic.h"
#include "mock/common/MockAbstractItemModel.h"
#include "mock/logic/MockDataProvider.h"
#include "mock/logic/MockFileSystemController.h"
#include "mock/logic/MockImageViewerController.h"
#include "mock/logic/MockModelProvider.h"
#include "mock/logic/MockProgressController.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct ImageViewerControllerControllerTest : testing::Test
{
#define IMAGE_VIEWER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(ModelProvider)                                       \
	X(BookInfoProvider)                                    \
	X(FileSystemController)                                \
	X(MainProgressController)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	IMAGE_VIEWER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	std::shared_ptr<testing::StrictMock<MockAbstractItemModel>> model { std::make_shared<testing::StrictMock<MockAbstractItemModel>>() };

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		IMAGE_VIEWER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef IMAGE_VIEWER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO

	//	std::shared_ptr<DB::IDatabaseWritable> databaseWritable { CreateDatabase<DB::IDatabaseWritable>() };
	//	std::shared_ptr<DB::IDatabase>         database { CreateDatabase<DB::IDatabase>() };
	//	CollectionContent                      collectionContent { GetCollectionContent(*database) };

	testing::StrictMock<MockImageViewerControllerObserver> observer;

	std::shared_ptr<IImageViewerController> controller;

	void SetUp() override
	{
		EXPECT_CALL(*m_ModelProvider, CreateImageModel).WillOnce(testing::Return(model));
		EXPECT_CALL(*m_BookInfoProvider, DoRegisterObserver);
		EXPECT_CALL(*m_BookInfoProvider, RequestRoot);
		controller = di.Resolve<IImageViewerController>();
		ASSERT_TRUE(!!controller);
		ASSERT_NO_THROW(controller->RegisterObserver(&observer));
	}

	void TearDown() override
	{
		ASSERT_NO_THROW(controller->UnregisterObserver(&observer));
	}

	void TestSave(const bool stopped = false) const
	{
		QEventLoop eventLoop;

		auto progressItem = std::make_unique<testing::StrictMock<MockProgressControllerItem>>();
		EXPECT_CALL(*progressItem, IsStopped).WillOnce(testing::Return(stopped));
		EXPECT_CALL(*progressItem, Increment).WillOnce([&](const auto) {
			eventLoop.exit();
		});

		EXPECT_CALL(*m_MainProgressController, Add).WillOnce(testing::Return(std::move(progressItem)));

		EXPECT_CALL(*m_FileSystemController, Write).WillOnce([=](const QString&, const QByteArray& bytes) {
			return stopped ? 0 : bytes.size();
		});

		EXPECT_CALL(*model, data(testing::_, ImageModelRole::FileName)).WillOnce(testing::Return("image"));

		EXPECT_CALL(*model, setData(testing::_, testing::_, ImageModelRole::Save)).WillOnce([this](const QModelIndex& index, const QVariant&, const int role) {
			model->OnDataChanged(index, index, { role });
			return true;
		});
		if (stopped)
		{
			EXPECT_CALL(*model, setData(testing::_, testing::_, ImageModelRole::SaveStop)).WillOnce(testing::Return(true));
		}

		EXPECT_NO_THROW(controller->Save("folder", { model->CreateIndex(0, 0) }));
		eventLoop.exec();
	}
};

TEST_F(ImageViewerControllerControllerTest, OnBooksSelected)
{
	EXPECT_CALL(*model, setData(testing::_, testing::_, ImageModelRole::BooksRoot)).WillOnce(testing::Return(true));
	m_BookInfoProvider->Perform(&IBookInfoProvider::IObserver::OnBooksSelected, NavigationMode::Authors, IDataItem::Ptr {});
}

TEST_F(ImageViewerControllerControllerTest, Reset)
{
	EXPECT_CALL(*model, rowCount).WillOnce(testing::Return(0));
	EXPECT_CALL(observer, OnCountChanges(0));
	EXPECT_CALL(observer, OnImageReceived(QImage {}, QString {}));
	model->OnModelReset();
}

TEST_F(ImageViewerControllerControllerTest, RowsInserted)
{
	EXPECT_CALL(*model, rowCount).WillRepeatedly(testing::Return(43));
	EXPECT_CALL(observer, OnCountChanges(43));
	model->OnRowsInserted({}, 0, 42);
}

TEST_F(ImageViewerControllerControllerTest, GetImageModel)
{
	EXPECT_TRUE(!!controller->GetImageModel());
}

TEST_F(ImageViewerControllerControllerTest, SetImageSize)
{
	QEventLoop eventLoop;
	EXPECT_CALL(*model, setData(QModelIndex {}, QVariant { 42 }, ImageModelRole::ImageSize)).WillOnce([this](const QModelIndex&, const QVariant&, const int role) {
		const auto index = model->CreateIndex(0, 0);
		model->OnDataChanged(index, index, { role });
		return true;
	});
	EXPECT_CALL(*model, setData(QModelIndex {}, QVariant { 137 }, ImageModelRole::ImageSize)).WillOnce([&](const QModelIndex&, const QVariant&, const int role) {
		const auto index = model->CreateIndex(0, 0);
		model->OnDataChanged(index, index, { role });
		eventLoop.exit();
		return true;
	});
	EXPECT_NO_THROW(controller->SetImageSize(42));
	EXPECT_NO_THROW(controller->SetImageSize(137));
	eventLoop.exec();
}

TEST_F(ImageViewerControllerControllerTest, PrepareImage)
{
	const auto index = model->CreateIndex(0, 0);
	EXPECT_CALL(*model, data(testing::_, ImageModelRole::Ready)).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_CALL(*model, setData(testing::_, testing::_, ImageModelRole::Prepare)).WillOnce([&](const QModelIndex&, const QVariant&, const int role) {
		model->OnDataChanged(index, index, { role });
		return true;
	});
	EXPECT_NO_THROW(controller->PrepareImage(index));
	EXPECT_NO_THROW(controller->PrepareImage(index));
}

TEST_F(ImageViewerControllerControllerTest, RequestImage)
{
	QEventLoop   eventLoop;
	const auto   index = model->CreateIndex(0, 0);
	const QImage image({ 32, 32 }, QImage::Format_Grayscale8);
	EXPECT_CALL(*model, index).WillOnce(testing::Return(index));
	EXPECT_CALL(*model, data(testing::_, ImageModelRole::Image)).WillOnce(testing::Return(QVariant {})).WillOnce(testing::Return(QVariant { image }));
	EXPECT_CALL(*model, data(testing::_, Qt::ToolTipRole)).WillOnce(testing::Return(QVariant { QString { "image tooltip" } }));
	EXPECT_CALL(*model, setData(testing::_, testing::_, ImageModelRole::Image)).WillOnce([&](const QModelIndex&, const QVariant&, const int role) {
		model->OnDataChanged(index, index, { role });
		return true;
	});
	EXPECT_CALL(observer, OnImageReceived).WillOnce([&](const QImage&, const QString&) {
		eventLoop.exit();
	});
	EXPECT_NO_THROW(controller->RequestImage(index));
	eventLoop.exec();
}

TEST_F(ImageViewerControllerControllerTest, Filter)
{
	QEventLoop eventLoop;

	EXPECT_CALL(observer, OnCountChanges).WillOnce([&](int) {
		eventLoop.exit();
	});
	EXPECT_CALL(*model, rowCount).WillOnce(testing::Return(42));
	EXPECT_CALL(*model, setData(testing::_, QVariant { QString {} }, ImageModelRole::Filter)).WillOnce([&](const QModelIndex&, const QVariant&, const int) {
		return true;
	});
	EXPECT_NO_THROW(controller->Filter("ab"));
	eventLoop.exec();

	EXPECT_CALL(observer, OnCountChanges).WillOnce([&](int) {
		eventLoop.exit();
	});
	EXPECT_CALL(*model, rowCount).WillOnce(testing::Return(7));
	EXPECT_CALL(*model, setData(testing::_, QVariant { QString { "abc" } }, ImageModelRole::Filter)).WillOnce([&](const QModelIndex&, const QVariant&, const int) {
		return true;
	});
	EXPECT_NO_THROW(controller->Filter("abc"));
	eventLoop.exec();
}

TEST_F(ImageViewerControllerControllerTest, SaveEmpty)
{
	EXPECT_NO_THROW(controller->Save("folder", {}));
}

TEST_F(ImageViewerControllerControllerTest, Save)
{
	EXPECT_CALL(*model, data(testing::_, ImageModelRole::Save)).WillOnce([](const QModelIndex&, int) {
		QImage image({ 9, 12, QImage::Format_BGR888 });
		image.fill(Qt::blue);
		return image;
	});
	TestSave();
}

TEST_F(ImageViewerControllerControllerTest, SaveStopped)
{
	EXPECT_CALL(*model, data(testing::_, ImageModelRole::Save)).WillOnce([](const QModelIndex&, int) {
		QImage image({ 13, 7 }, QImage::Format_ARGB32);
		image.fill(Qt::transparent);
		return image;
	});
	TestSave(true);
}

} // namespace
