#include <QBuffer>

#include <gtest/gtest.h>

#include "interface/logic/ILogicFactory.h"
#include "interface/logic/IZipFactory.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

auto CreateZipFiles()
{
	auto zipFiles = IZip::CreateZipFileController();
	zipFiles->AddFile("file1", "1234567890");
	zipFiles->AddFile("file2", "qwertyuiop");
	zipFiles->AddFile("file3", "asdfghjkl;");
	zipFiles->AddFile("file4", "zxcvbnm,./");
	return zipFiles;
}

struct ZipFactoryTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	std::shared_ptr<const ILogicFactory> logicFactory { di.Resolve<ILogicFactory>() };
	std::shared_ptr<IZipFactory>         zipFactory;

	void SetUp() override
	{
		ASSERT_TRUE(!!logicFactory);

		zipFactory = di.Resolve<IZipFactory>();
		ASSERT_TRUE(!!zipFactory);
	}
};

TEST_F(ZipFactoryTest, Stream)
{
	QByteArray bytes;
	{
		QBuffer stream(&bytes);
		stream.open(QIODevice::WriteOnly);
		const auto zip = zipFactory->WriteStream(stream, IZip::Format::Zip);
		EXPECT_TRUE(zip->Write(*CreateZipFiles()));
	}

	{
		QBuffer stream(&bytes);
		stream.open(QIODevice::ReadOnly);
		const auto zip = zipFactory->ReadStream(stream);
		EXPECT_EQ(zip->GetFileNameList().size(), 4);
	}
}

TEST_F(ZipFactoryTest, File)
{
	const auto temporaryDir = logicFactory->CreateTemporaryDir();
	const auto file         = temporaryDir->filePath("test.7z");
	{
		const auto zip = zipFactory->WriteFile(file, IZip::Format::SevenZip);
		EXPECT_TRUE(zip->Write(*CreateZipFiles()));
	}
	{
		const auto zip = zipFactory->ReadFile(file);
		EXPECT_EQ(zip->GetFileNameList().size(), 4);
	}
}

} // namespace
