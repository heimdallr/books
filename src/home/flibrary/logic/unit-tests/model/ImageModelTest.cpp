#include <thread>

#include <QAbstractItemModel>
#include <QBuffer>
#include <QCoreApplication>
#include <QEventLoop>
#include <QImage>

#include <gtest/gtest.h>

#include "interface/constants/ImageModelRole.h"
#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IModelProvider.h"

#include "logic/data/DataItem.h"
#include "logic/di_logic.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockFileSystemController.h"
#include "mock/logic/MockZipFactory.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct ImageModelTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
	X(DatabaseProvider)       \
	X(FileSystemController)   \
	X(CollectionProvider)     \
	X(ZipFactory)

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
	std::shared_ptr<IModelProvider>         modelProvider;
	CollectionTest                          collection;
	IDataItem::Ptr                          root;
	testing::StrictMock<MockIODevice>       ioStream;
	QByteArray                              imageBody;
	qint64                                  imageBodyPosition { 0 };

	std::shared_ptr<QAbstractItemModel> model;

	void SetUp() override
	{
		factory = di.Resolve<IDataItemFactory>();
		ASSERT_TRUE(!!factory);

		modelProvider = di.Resolve<IModelProvider>();
		ASSERT_TRUE(!!modelProvider);

		collection.SetFolder("folder");
		EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).WillRepeatedly(testing::ReturnRef(collection));

		root                  = factory->CreateBookItem();
		const auto navigation = root->AppendChild(factory->CreateNavigationItem());
		const auto book       = navigation->AppendChild(factory->CreateBookItem());
		book->SetId("42");
		book->SetData("Title_42", BookItem::Column::Title);
		book->SetData("Author_42", BookItem::Column::AuthorFull);
		book->SetData("1.zip", BookItem::Column::Folder);
		book->SetData("42.fb2", BookItem::Column::FileName);
	}

	void CreateModel()
	{
		QEventLoop eventLoop;
		model = modelProvider->CreateImageModel();
		ASSERT_TRUE(!!model);
		QObject::connect(model.get(), &QAbstractItemModel::rowsInserted, model.get(), [&] {
			eventLoop.exit();
		});

		auto zipStream = std::make_unique<testing::StrictMock<MockZipStream>>();
		EXPECT_CALL(ioStream, DoOpen).WillOnce(testing::Return(true));
		EXPECT_TRUE(ioStream.open(QIODevice::ReadOnly));
		EXPECT_CALL(ioStream, readData).Times(testing::AnyNumber()).WillRepeatedly([this](char* data, const qint64 maxLength) {
			std::span  tail { imageBody.constBegin() + imageBodyPosition, static_cast<size_t>(imageBody.size() - imageBodyPosition) };
			const auto length  = std::min(static_cast<qint64>(tail.size()), maxLength);
			imageBodyPosition += length;
			std::ranges::copy_n(tail.begin(), length, data);
			return length;
		});
		EXPECT_CALL(*zipStream, GetStream).WillOnce(testing::ReturnRef(ioStream));

		auto zipCovers = std::make_unique<testing::StrictMock<MockZip>>();
		EXPECT_CALL(*zipCovers, Read).WillOnce(testing::Return(std::move(zipStream)));
		EXPECT_CALL(*zipCovers, GetFileNameList).WillOnce(testing::Return(QStringList { "42" }));
		EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(std::move(zipCovers))).WillOnce(testing::Return(nullptr));

		EXPECT_CALL(*m_FileSystemController, Exists).WillRepeatedly(testing::Return(true));
		EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::move(root)), ImageModelRole::BooksRoot));

		eventLoop.exec();
	}
};

TEST_F(ImageModelTest, NoImageFiles)
{
	QEventLoop eventLoop;
	model = modelProvider->CreateImageModel();
	ASSERT_TRUE(!!model);
	QObject::connect(model.get(), &QAbstractItemModel::modelReset, model.get(), [&] {
		eventLoop.exit();
	});
	EXPECT_CALL(*m_FileSystemController, Exists).WillRepeatedly(testing::Return(false));
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::move(root)), ImageModelRole::BooksRoot));
	eventLoop.exec();
	EXPECT_EQ(model->rowCount(), 0);
}

TEST_F(ImageModelTest, BadImageArchives)
{
	QEventLoop eventLoop;
	model = modelProvider->CreateImageModel();
	ASSERT_TRUE(!!model);
	int counter = 0;
	EXPECT_CALL(*m_ZipFactory, ReadFile).WillRepeatedly([&](const QString&, auto) {
		if (++counter == 2)
			eventLoop.exit();
		return std::unique_ptr<IZip> {};
	});
	EXPECT_CALL(*m_FileSystemController, Exists).WillRepeatedly(testing::Return(true));
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::move(root)), ImageModelRole::BooksRoot));
	eventLoop.exec();
}

TEST_F(ImageModelTest, CreateModelEmpty)
{
	model = modelProvider->CreateImageModel();
	ASSERT_TRUE(!!model);

	auto zipCovers = std::make_unique<testing::StrictMock<MockZip>>();
	EXPECT_CALL(*zipCovers, GetFileNameList).WillOnce(testing::Return(QStringList { "43" }));
	EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(std::move(zipCovers))).WillOnce(testing::Return(std::unique_ptr<IZip> {}));

	EXPECT_CALL(*m_FileSystemController, Exists).WillRepeatedly(testing::Return(true));
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::move(root)), ImageModelRole::BooksRoot));

	QCoreApplication::processEvents();
	std::this_thread::sleep_for(std::chrono::seconds(1));
	QCoreApplication::processEvents();
	std::this_thread::sleep_for(std::chrono::seconds(1));
	QCoreApplication::processEvents();

	EXPECT_EQ(model->rowCount(), 0);
}

TEST_F(ImageModelTest, CreateModel)
{
	QEventLoop eventLoop;
	model = modelProvider->CreateImageModel();
	ASSERT_TRUE(!!model);
	int counter = 0;
	QObject::connect(model.get(), &QAbstractItemModel::rowsInserted, model.get(), [&] {
		if (++counter == 2)
			eventLoop.exit();
	});

	auto zipCovers = std::make_unique<testing::StrictMock<MockZip>>();
	EXPECT_CALL(*zipCovers, GetFileNameList).WillOnce(testing::Return(QStringList { "42", "43" }));
	auto zipImages = std::make_unique<testing::StrictMock<MockZip>>();
	EXPECT_CALL(*zipImages, GetFileNameList).WillOnce(testing::Return(QStringList { "42/1", "42/2" }));
	EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(std::move(zipCovers))).WillOnce(testing::Return(std::move(zipImages)));

	EXPECT_CALL(*m_FileSystemController, Exists).WillRepeatedly(testing::Return(true));
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::move(root)), ImageModelRole::BooksRoot));
	eventLoop.exec();
	EXPECT_EQ(model->rowCount(), 3);
	EXPECT_EQ(model->rowCount(model->index(0, 0)), 0);
}

TEST_F(ImageModelTest, GetDataEmpty)
{
	QEventLoop eventLoop;
	model = modelProvider->CreateImageModel();
	ASSERT_TRUE(!!model);
	QObject::connect(model.get(), &QAbstractItemModel::rowsInserted, model.get(), [&] {
		eventLoop.exit();
	});

	auto zipCovers = std::make_unique<testing::StrictMock<MockZip>>();
	EXPECT_CALL(*zipCovers, GetFileNameList).WillOnce(testing::Return(QStringList { "42" }));
	EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(std::move(zipCovers))).WillOnce(testing::Return(nullptr));

	EXPECT_CALL(*m_FileSystemController, Exists).WillRepeatedly(testing::Return(true));
	EXPECT_TRUE(model->setData({}, QVariant::fromValue(std::move(root)), ImageModelRole::BooksRoot));
	eventLoop.exec();

	bool called = false;
	QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		called = true;
	});
	EXPECT_TRUE(model->setData({}, 42, ImageModelRole::ImageSize));
	EXPECT_TRUE(called);
	called = false;
	EXPECT_FALSE(model->setData({}, 42, ImageModelRole::ImageSize));
	EXPECT_FALSE(called);

	EXPECT_EQ(model->index(0, 0).data(Qt::DecorationRole).value<QImage>().size(), QSize(42, 42));
	EXPECT_EQ(model->index(0, 0).data(Qt::ToolTipRole).toString(), R"(Author_42. Title_42
Cover)");
	EXPECT_EQ(model->index(0, 0).data(ImageModelRole::Author).toString(), "Author_42");
	EXPECT_EQ(model->index(0, 0).data(ImageModelRole::Title).toString(), "Title_42");
	EXPECT_EQ(model->index(0, 0).data(ImageModelRole::FileName).toString(), "42");
	EXPECT_FALSE(model->index(0, 0).data(ImageModelRole::Ready).toBool());
	EXPECT_FALSE(model->index(0, 0).data(ImageModelRole::Image).isValid());
	EXPECT_TRUE(model->index(0, 0).data(ImageModelRole::Save).toString().isEmpty());
	EXPECT_FALSE(model->index(0, 0).data(ImageModelRole::Last).isValid());
}

TEST_F(ImageModelTest, PrepareBadImage)
{
	imageBody = "bad image body";
	QEventLoop eventLoop;
	CreateModel();

	QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		eventLoop.exit();
	});
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Prepare));
	eventLoop.exec();

	EXPECT_FALSE(model->index(0, 0).data(ImageModelRole::Ready).toBool());
}

TEST_F(ImageModelTest, Prepare)
{
	{
		QImage  image(42, 37, QImage::Format_Grayscale8);
		QBuffer buffer(&imageBody);
		buffer.open(QIODevice::WriteOnly);
		image.save(&buffer, "jpg");
	}

	QEventLoop eventLoop;
	CreateModel();

	QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		eventLoop.exit();
	});
	EXPECT_TRUE(model->setData({}, 32, ImageModelRole::ImageSize));
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Prepare));
	eventLoop.exec();

	EXPECT_TRUE(model->index(0, 0).data(ImageModelRole::Ready).toBool());
}

TEST_F(ImageModelTest, Image)
{
	{
		QImage  image(32, 32, QImage::Format_Grayscale8);
		QBuffer buffer(&imageBody);
		buffer.open(QIODevice::WriteOnly);
		image.save(&buffer, "jpg");
	}

	QEventLoop eventLoop;
	CreateModel();

	QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		eventLoop.exit();
	});
	EXPECT_TRUE(model->setData({}, 32, ImageModelRole::ImageSize));
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Image));
	eventLoop.exec();
}

TEST_F(ImageModelTest, Save)
{
	{
		QImage  image(32, 32, QImage::Format_Grayscale8);
		QBuffer buffer(&imageBody);
		buffer.open(QIODevice::WriteOnly);
		image.save(&buffer, "jpg");
	}

	QEventLoop eventLoop;
	CreateModel();

	QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		eventLoop.exit();
	});
	EXPECT_TRUE(model->setData({}, 32, ImageModelRole::ImageSize));
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Save));
	eventLoop.exec();
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::SaveStop));
}

TEST_F(ImageModelTest, FilterFake)
{
	imageBody = "fake image bytes";

	QEventLoop eventLoop;
	CreateModel();

	EXPECT_TRUE(model->setData({}, 32, ImageModelRole::ImageSize));
	const auto connection = QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		if (eventLoop.isRunning())
			eventLoop.exit();
	});
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Prepare));
	eventLoop.exec();
	QObject::disconnect(connection);

	EXPECT_TRUE(model->setData({}, "fake filter", ImageModelRole::Filter));
	EXPECT_EQ(model->rowCount(), 0);
}

TEST_F(ImageModelTest, FilterAuthor)
{
	imageBody = "fake image bytes";

	QEventLoop eventLoop;
	CreateModel();

	EXPECT_TRUE(model->setData({}, 32, ImageModelRole::ImageSize));
	const auto connection = QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		if (eventLoop.isRunning())
			eventLoop.exit();
	});
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Prepare));
	eventLoop.exec();
	QObject::disconnect(connection);

	EXPECT_TRUE(model->setData({}, "Author_42", ImageModelRole::Filter));
	EXPECT_EQ(model->rowCount(), 1);
}

TEST_F(ImageModelTest, FilterTitle)
{
	imageBody = "fake image bytes";

	QEventLoop eventLoop;
	CreateModel();

	EXPECT_TRUE(model->setData({}, 32, ImageModelRole::ImageSize));
	const auto connection = QObject::connect(model.get(), &QAbstractItemModel::dataChanged, model.get(), [&] {
		if (eventLoop.isRunning())
			eventLoop.exit();
	});
	EXPECT_TRUE(model->setData(model->index(0, 0), {}, ImageModelRole::Prepare));
	eventLoop.exec();
	QObject::disconnect(connection);

	EXPECT_TRUE(model->setData({}, "Title_42", ImageModelRole::Filter));
	EXPECT_EQ(model->rowCount(), 1);
}

} // namespace
