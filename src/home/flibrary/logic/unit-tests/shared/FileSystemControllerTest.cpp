#include <QFile>

#include <gtest/gtest.h>

#include "interface/logic/IFileSystemController.h"
#include "interface/logic/ILogicFactory.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

QByteArray CreateTestFile(const QString& path)
{
	QByteArray result = "12345 42";
	QFile      file(path);
	EXPECT_TRUE(file.open(QIODevice::WriteOnly));
	EXPECT_EQ(file.write(result), result.size());
	return result;
}

struct FileSystemControllerTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	std::shared_ptr<const ILogicFactory>                logicFactory { di.Resolve<ILogicFactory>() };
	std::shared_ptr<const ILogicFactory::ITemporaryDir> temporaryDir { logicFactory->CreateTemporaryDir() };
	std::shared_ptr<const IFileSystemController>        controller;

	void SetUp() override
	{
		ASSERT_TRUE(!!logicFactory);

		controller = di.Resolve<IFileSystemController>();
		ASSERT_TRUE(!!controller);
	}
};

TEST_F(FileSystemControllerTest, Exists)
{
	const auto path = temporaryDir->filePath("file.txt");
	EXPECT_FALSE(controller->Exists(path));
	CreateTestFile(path);
	EXPECT_TRUE(controller->Exists(path));
}

TEST_F(FileSystemControllerTest, Create)
{
	const auto path = temporaryDir->filePath("file.txt");
	{
		const auto stream = controller->Create(path);
		ASSERT_TRUE(!!stream);
		ASSERT_TRUE(stream->open(QIODevice::WriteOnly));
		stream->write("qwerty 42");
	}
	ASSERT_TRUE(QFile::exists(path));
	{
		const auto stream = controller->Create(path);
		ASSERT_TRUE(!!stream);
		EXPECT_TRUE(stream->open(QIODevice::ReadOnly));
	}
}

TEST_F(FileSystemControllerTest, ReadFailed)
{
	const auto path = temporaryDir->filePath("file.txt");
	EXPECT_TRUE(controller->Read(path).isEmpty());
}

TEST_F(FileSystemControllerTest, Read)
{
	const auto path  = temporaryDir->filePath("file.txt");
	const auto bytes = CreateTestFile(path);
	EXPECT_EQ(controller->Read(path), bytes);
}

TEST_F(FileSystemControllerTest, WriteFailed)
{
	EXPECT_EQ(controller->Write("/", "12345"), 0);
	const auto path = temporaryDir->filePath("file");
	EXPECT_EQ(controller->Write(path, "12345"), 5);
	EXPECT_ANY_THROW(controller->Write(path + "/sub/test.txt", "12345"));
}

TEST_F(FileSystemControllerTest, Write)
{
	const auto path = temporaryDir->filePath("file.txt");
	EXPECT_EQ(controller->Write(path, "12345"), 5);
	QFile file(path);
	ASSERT_TRUE(file.open(QIODevice::ReadOnly));
	EXPECT_EQ(file.readAll(), "12345");
}

TEST_F(FileSystemControllerTest, Remove)
{
	const auto path = temporaryDir->filePath("file.txt");

	EXPECT_FALSE(QFile::exists(path));
	EXPECT_TRUE(controller->Remove(path));

	const auto bytes = CreateTestFile(path);
	EXPECT_TRUE(QFile::exists(path));
	EXPECT_TRUE(controller->Remove(path));

	QFile file(path);
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	EXPECT_TRUE(QFile::exists(path));
	EXPECT_FALSE(controller->Remove(temporaryDir->path()));
}

} // namespace
