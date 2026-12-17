#include <QBuffer>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "fnd/StrUtil.h"

#include "database/interface/ICommand.h"
#include "database/interface/IQuery.h"
#include "database/interface/ITransaction.h"

#include "interface/logic/IReaderController.h"

#include "logic/di_logic.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockDesktopServices.h"
#include "mock/logic/MockFileSystemController.h"
#include "mock/logic/MockLogicFactory.h"
#include "mock/logic/MockZipFactory.h"
#include "mock/platform/MockPlatformUtil.h"
#include "mock/ui/MockUiFactory.h"
#include "mock/util/MockImageRestorer.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Platform::Test;
using namespace HomeCompa::Platform;
using namespace HomeCompa::Test;
using namespace HomeCompa;

using Util::IImageRestorer;
using Util::Test::MockImageRestorer;

struct ReaderControllerTest : testing::Test
{
#define READER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(CollectionProvider)                            \
	X(DatabaseProvider)                              \
	X(DesktopServices)                               \
	X(FileSystemController)                          \
	X(PlatformUtilProvider)                          \
	X(ImageRestorer)                                 \
	X(LogicFactory)                                  \
	X(ZipFactory)                                    \
	X(UiFactory)                                     \
	X(Settings)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	READER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM
	std::shared_ptr<testing::StrictMock<MockTemporaryDir>> temporaryDir { std::make_shared<testing::StrictMock<MockTemporaryDir>>() };

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		READER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
		builder.registerInstance(temporaryDir).as<ILogicFactory::ITemporaryDir>();
	} };
#undef READER_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO

	std::shared_ptr<DB::IDatabaseWritable> databaseWritable { CreateDatabase<DB::IDatabaseWritable>() };
	std::shared_ptr<DB::IDatabase>         database { CreateDatabase<DB::IDatabase>() };
	CollectionContent                      collectionContent { GetCollectionContent(*database) };

	CollectionTest collection;

	std::shared_ptr<IReaderController> readerController;

	void SetUp() override
	{
		readerController = di.Resolve<IReaderController>();
		ASSERT_TRUE(!!readerController);
	}

	void PrepareReadTest(const QString& ext = "fb2", const bool stop = false)
	{
		if (ext != "fb2")
		{
			const auto tr = databaseWritable->CreateTransaction();
			tr->CreateCommand(std::format("update Books set Ext = '.{}'", ext))->Execute();
			tr->Commit();
		}

		EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).Times(testing::AnyNumber()).WillRepeatedly(testing::ReturnRef(collection));
		EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
			task.task (*database)(0);
			return 0;
		});

		auto    zip    = std::make_unique<testing::StrictMock<MockZip>>();
		auto    stream = std::make_unique<testing::StrictMock<MockZipStream>>();
		QBuffer buffer;
		EXPECT_CALL(*stream, GetStream).WillOnce(testing::ReturnRef(buffer));
		EXPECT_CALL(*zip, Read).WillOnce(testing::Return(std::move(stream)));
		EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Return(std::move(zip)));
		if (stop)
			return;

		EXPECT_CALL(*temporaryDir, filePath).WillOnce(testing::Return(QString("folder/file.%1").arg(ext)));
		EXPECT_CALL(*m_LogicFactory, CreateSettingsStub).WillOnce(testing::Return(m_Settings));
		EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/Encoding/read" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
		EXPECT_CALL(*m_ImageRestorer, PrepareToExport).WillOnce(testing::Return(QByteArray { "12345" }));
	}
};

TEST_F(ReaderControllerTest, ReadRandomBookNoBooks)
{
	EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
		task.task (*database)(0);
		return 0;
	});
	EXPECT_NO_THROW(readerController->ReadRandomBook("fr"));
}

TEST_F(ReaderControllerTest, ReadRandomBook)
{
	PrepareReadTest();
	EXPECT_CALL(*m_DatabaseProvider, Execute)
		.WillOnce([this](auto&& task, int) {
			task.task (*database)(0);
			return 0;
		})
		.RetiresOnSaturation();
	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Cancel));

	EXPECT_NO_THROW(readerController->ReadRandomBook("sq"));
}

TEST_F(ReaderControllerTest, ReaderError)
{
	EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).Times(testing::AnyNumber()).WillRepeatedly(testing::ReturnRef(collection));
	EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
		task.task (*database)(0);
		return 0;
	});

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));

	EXPECT_CALL(*m_ZipFactory, ReadFile).WillOnce(testing::Throw(std::runtime_error("error")));
	EXPECT_CALL(*m_UiFactory, ShowError);

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

//TEST_F(ReaderControllerTest, ReaderNotExistsAndCancel)
//{
//	PrepareReadTest();
//
//	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
//	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
//	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
//	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
//	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
//	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
//	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
//	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Cancel));
//
//	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
//}

TEST_F(ReaderControllerTest, ReaderEpub)
{
	PrepareReadTest("epub");

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/epub" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Cancel));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderNotExistsSelectAndCancel)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString {}));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderNotExistsSelect)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString { "another_reader_app_executable" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/RelativePaths" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { true }));
	EXPECT_CALL(*m_Settings, Set(QString { "Reader/fb2" }, testing::_, true)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, GetParentObject).WillOnce(testing::Return(nullptr));
	EXPECT_CALL(*m_LogicFactory, StartReader).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_DatabaseProvider, GetDatabaseWritable).WillOnce(testing::Return(CreateDatabase<DB::IDatabaseWritable>()));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/AutoRateOnRead" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { 3 }));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, FileNameTemplate)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "file.%file_ext%" }));
	EXPECT_CALL(*m_LogicFactory, GetCurrentExtractedBook()).WillOnce(testing::Return(Util::ExtractedBook {}));
	EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Cancel));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderNotStarted)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "reader_app_executable" }));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, GetParentObject).WillOnce(testing::Return(nullptr));
	EXPECT_CALL(*m_LogicFactory, StartReader).WillOnce(testing::Return(false));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderCancelDefault)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(5));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_PlatformUtilProvider, IsRegisteredExtension).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Cancel));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderSetDefaultNotOpenCancel)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(5));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_PlatformUtilProvider, IsRegisteredExtension).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes)).WillOnce(testing::Return(QMessageBox::Cancel));
	EXPECT_CALL(*m_Settings, Set(QString { "Reader/fb2" }, testing::_, true)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_Settings, Remove(QString { "Reader/fb2" }));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderSetDefaultNotOpenSelectCancel)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(5));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_PlatformUtilProvider, IsRegisteredExtension).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_Settings, Set(QString { "Reader/fb2" }, testing::_, true)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_Settings, Remove(QString { "Reader/fb2" }));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes)).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString {}));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderExtRegisteredSetDefault)
{
	PrepareReadTest();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(5));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_PlatformUtilProvider, IsRegisteredExtension).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::Yes));
	EXPECT_CALL(*m_Settings, Set(QString { "Reader/fb2" }, testing::_, true)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_DesktopServices, OpenUrl).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_DatabaseProvider, GetDatabaseWritable).WillOnce(testing::Return(CreateDatabase<DB::IDatabaseWritable>()));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/AutoRateOnRead" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderExtRegisteredNoDefaultCancel)
{
	PrepareReadTest();
	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::ShiftModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(5));
	EXPECT_CALL(*m_Settings, Remove(QString { "Reader/fb2" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_PlatformUtilProvider, IsRegisteredExtension).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString {}));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderExtNotRegistered)
{
	PrepareReadTest();
	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::ShiftModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(true)).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
	EXPECT_CALL(*m_FileSystemController, Write).WillOnce(testing::Return(5));
	EXPECT_CALL(*m_Settings, Remove(QString { "Reader/fb2" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_PlatformUtilProvider, IsRegisteredExtension).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString { "reader_application" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/RelativePaths" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { false }));
	EXPECT_CALL(*m_Settings, Set(QString { "Reader/fb2" }, testing::_, true)).WillOnce(testing::Return(true));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderZipEmptyDiscard)
{
	PrepareReadTest("zip", true);

	auto subZip = std::make_unique<testing::StrictMock<MockZip>>();
	auto stream = std::make_unique<testing::StrictMock<MockZipStream>>();
	EXPECT_CALL(*subZip, GetFileNameList).WillOnce(testing::Return(QStringList {}));
	EXPECT_CALL(*m_ZipFactory, ReadStream).WillOnce(testing::Return(std::move(subZip)));

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "folder" }));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(QString { "folder" })).WillOnce(testing::Return(temporaryDir));

	EXPECT_CALL(*temporaryDir, path).WillOnce(testing::Return("tempPath"));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString {}));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderZipEmptyExt)
{
	PrepareReadTest("zip", true);

	auto    subZip = std::make_unique<testing::StrictMock<MockZip>>();
	auto    stream = std::make_unique<testing::StrictMock<MockZipStream>>();
	QBuffer buffer;

	EXPECT_CALL(*subZip, GetFileNameList).WillOnce(testing::Return(QStringList {}));
	EXPECT_CALL(*m_ZipFactory, ReadStream).WillOnce(testing::Return(std::move(subZip)));

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "folder" }));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(QString { "folder" })).WillOnce(testing::Return(temporaryDir));

	EXPECT_CALL(*temporaryDir, path).WillOnce(testing::Return("tempPath"));
	EXPECT_CALL(*m_UiFactory, GetOpenFileName).WillOnce(testing::Return(QString { "file_wo_ext" }));
	EXPECT_CALL(*m_UiFactory, ShowError);

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderZipFb2)
{
	PrepareReadTest("zip");

	auto    subZip = std::make_unique<testing::StrictMock<MockZip>>();
	auto    stream = std::make_unique<testing::StrictMock<MockZipStream>>();
	QBuffer buffer;
	EXPECT_CALL(*stream, GetStream).WillOnce(testing::ReturnRef(buffer));
	EXPECT_CALL(*subZip, GetFileNameList).WillOnce(testing::Return(QStringList { "file.fb2" }));
	EXPECT_CALL(*subZip, Read).WillOnce(testing::Return(std::move(stream)));
	EXPECT_CALL(*m_ZipFactory, ReadStream).WillOnce(testing::Return(std::move(subZip)));

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "folder" }));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(QString { "folder" })).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).Times(2).WillRepeatedly(testing::Return(QVariant { "fb2_reader_app" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFileNameTemplate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "12345" }));

	std::ignore = temporaryDir->filePath("workaround, do not remove!");
	EXPECT_CALL(*temporaryDir, filePath).Times(2).WillRepeatedly(testing::Return("folder/file.fb2"));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

TEST_F(ReaderControllerTest, ReaderZipFb2Docx)
{
	PrepareReadTest("zip");

	auto subZip = std::make_unique<testing::StrictMock<MockZip>>();
	EXPECT_CALL(*subZip, GetFileNameList).WillOnce(testing::Return(QStringList { "file.fb2", "file.docx" }));
	QBuffer buffer;

	EXPECT_CALL(*subZip, Read).Times(2).WillRepeatedly([&](const QString&) {
		auto stream = std::make_unique<testing::StrictMock<MockZipStream>>();
		EXPECT_CALL(*stream, GetStream).WillOnce(testing::ReturnRef(buffer));
		return stream;
	});
	EXPECT_CALL(*m_ZipFactory, ReadStream).WillOnce(testing::Return(std::move(subZip)));

	EXPECT_CALL(*m_LogicFactory, CreateSettingsStub).WillOnce(testing::Return(m_Settings)).RetiresOnSaturation();
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/Encoding/read" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {})).RetiresOnSaturation();
	EXPECT_CALL(*m_ImageRestorer, PrepareToExport).WillOnce(testing::Return(QByteArray { "12345" })).RetiresOnSaturation();

	EXPECT_CALL(*m_UiFactory, GetKeyboardModifiers).WillOnce(testing::Return(Qt::NoModifier));
	EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Export/readFolder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant { "folder" }));
	EXPECT_CALL(*m_LogicFactory, CreateTemporaryDir(QString { "folder" })).WillOnce(testing::Return(temporaryDir));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/fb2" }, testing::Matcher<const QVariant&>(testing::_))).Times(2).WillRepeatedly(testing::Return(QVariant { "fb2_reader_app" }));
	EXPECT_CALL(*m_Settings, Get(QString { "Reader/docx" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
	EXPECT_CALL(*m_FileSystemController, Read).Times(2).WillRepeatedly(testing::Return(QByteArray { "12345" }));

	std::ignore = temporaryDir->filePath("workaround, do not remove!");
	EXPECT_CALL(*temporaryDir, filePath).Times(3).WillRepeatedly(testing::Return("folder/file.fb2"));
	EXPECT_CALL(*m_FileSystemController, Exists).WillOnce(testing::Return(false));
	EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));

	EXPECT_NO_THROW(readerController->Read(collectionContent.bookId));
}

} // namespace
