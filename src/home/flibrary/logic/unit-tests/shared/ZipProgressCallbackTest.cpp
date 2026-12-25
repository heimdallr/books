#include <QBuffer>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/ILogicFactory.h"
#include "interface/logic/IZipFactory.h"

#include "logic/di_logic.h"
#include "mock/logic/MockProgressController.h"
#include "unit-test-util/di.h"

#include "zip.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct ZipProgressCallbackTest : testing::Test
{
#define MOCK_ITEMS_X_MACRO(X) \
	X(ProgressController)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME { std::make_shared<testing::StrictMock<Mock##NAME>>() };
	MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef MOCK_ITEMS_X_MACRO

	std::shared_ptr<IZipFactory>            zipFactory;
	std::shared_ptr<IZip::ProgressCallback> progressCallback;
	std::function<bool()>                   isStopped { [] {
		return false;
	} };

	void SetUp() override
	{
		const auto logicFactory = di.Resolve<ILogicFactory>();
		ASSERT_TRUE(!!logicFactory);

		auto       progressItem = std::make_unique<testing::StrictMock<MockProgressControllerItem>>();
		EXPECT_CALL(*progressItem, Increment).Times(testing::AnyNumber());
		EXPECT_CALL(*progressItem, IsStopped).Times(testing::AnyNumber()).WillRepeatedly([this] {
			return isStopped();
		});
		EXPECT_CALL(*m_ProgressController, Add(100)).WillOnce(testing::Return(std::move(progressItem)));

		progressCallback = logicFactory->CreateZipProgressCallback(m_ProgressController);
		ASSERT_TRUE(!!progressCallback);

		zipFactory = di.Resolve<IZipFactory>();
		ASSERT_TRUE(!!zipFactory);
	}
};

TEST_F(ZipProgressCallbackTest, Stub)
{
	progressCallback->OnIncrement(0);

	QByteArray bytes;
	QBuffer    stream(&bytes);
	stream.open(QIODevice::WriteOnly);
	const auto zip      = zipFactory->WriteStream(stream, IZip::Format::Zip, std::move(progressCallback));
	const auto zipFiles = IZip::CreateZipFileController();
	EXPECT_TRUE(zip->Write(*zipFiles));
}

TEST_F(ZipProgressCallbackTest, Test)
{
	QByteArray bytes;
	QBuffer    stream(&bytes);
	stream.open(QIODevice::WriteOnly);
	const auto zip      = zipFactory->WriteStream(stream, IZip::Format::Zip, std::move(progressCallback));
	const auto zipFiles = IZip::CreateZipFileController();
	zipFiles->AddFile("file1", "1234567890");
	zipFiles->AddFile("file2", "qwertyuiop");
	zipFiles->AddFile("file3", "asdfghjkl;");
	zipFiles->AddFile("file4", "zxcvbnm,./");
	EXPECT_TRUE(zip->Write(*zipFiles));
}

TEST_F(ZipProgressCallbackTest, Stop)
{
	isStopped = [counter = 0]() mutable {
		return ++counter > 2;
	};
	QByteArray bytes;
	QBuffer    stream(&bytes);
	stream.open(QIODevice::WriteOnly);
	const auto zip      = zipFactory->WriteStream(stream, IZip::Format::Zip, std::move(progressCallback));
	const auto zipFiles = IZip::CreateZipFileController();
	zipFiles->AddFile("file1", "1234567890");
	zipFiles->AddFile("file2", "qwertyuiop");
	zipFiles->AddFile("file3", "asdfghjkl;");
	zipFiles->AddFile("file4", "zxcvbnm,./");
	EXPECT_FALSE(zip->Write(*zipFiles));
}

} // namespace
