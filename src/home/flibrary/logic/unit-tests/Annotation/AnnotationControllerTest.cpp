#include <future>
#include <mutex>
#include <thread>

#include <QCoreApplication>
#include <QThread>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "database/interface/ICommand.h"
#include "database/interface/IDatabase.h"
#include "database/interface/ITransaction.h"

#include "interface/constants/Enums.h"
#include "interface/logic/IAnnotationController.h"
#include "interface/logic/ILogicFactory.h"

#include "database/mock/MockCommand.h"
#include "database/mock/MockDatabase.h"
#include "database/mock/MockTransaction.h"
#include "logic/di_logic.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockFilterProvider.h"
#include "mock/logic/MockProgressController.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::DB::Test;
using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;
using namespace HomeCompa;

#define ANNOTATION_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO     \
ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(Settings)            \
ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(CollectionProvider)  \
ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(DatabaseProvider)    \
ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(ProgressController)  \
ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(FilterProvider)

struct AnnotationControllerTest : testing::Test
{
	CollectionTest collection;

#define ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::NiceMock<Mock##NAME>> m_##NAME = std::make_shared<testing::NiceMock<Mock##NAME>>();
	ANNOTATION_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO
#undef ANNOTATION_CONTROLLER_TEST_MOCK_ITEM

	std::vector<IDatabaseProvider::Task<DB::IDatabase>>         tasks;
	std::vector<IDatabaseProvider::Task<DB::IDatabaseWritable>> writableTasks;

	std::unique_ptr<DB::IDatabase> database { CreateDatabase<DB::IDatabase>() };
	QString                        bookId { QString::number(GetCollectionContent(*database).bookId) };

	std::promise<void> parseStarted;
	std::once_flag     parseStartedFlag;

	std::unique_ptr<DI> di { std::make_unique<DI>([this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define ANNOTATION_CONTROLLER_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		ANNOTATION_CONTROLLER_TEST_MOCK_ITEMS_X_MACRO
#undef ANNOTATION_CONTROLLER_TEST_MOCK_ITEM
	}) };

	std::shared_ptr<IAnnotationController> controller;

	void SetUp() override
	{
		ON_CALL(*m_CollectionProvider, ActiveCollectionExists).WillByDefault(testing::Return(true));
		ON_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).WillByDefault([this]() -> const Collection& {
			if (QThread::currentThread() != QCoreApplication::instance()->thread())
				std::call_once(parseStartedFlag, [this] {
					parseStarted.set_value();
				});
			return collection;
		});
		ON_CALL(*m_DatabaseProvider, Execute).WillByDefault([this](IDatabaseProvider::Task<DB::IDatabase>&& task, int) {
			tasks.emplace_back(std::move(task));
			return tasks.size();
		});
		ON_CALL(*m_DatabaseProvider, ExecuteWritable).WillByDefault([this](IDatabaseProvider::Task<DB::IDatabaseWritable>&& task, int) {
			writableTasks.emplace_back(std::move(task));
			return writableTasks.size();
		});

		controller = di->Resolve<IAnnotationController>();
	}

	void TearDown() override
	{
		DestroyController();
		DeliverQueuedResults();
	}

	Util::IExecutor::TaskResult RunDatabaseTask(const size_t index) const
	{
		return tasks[index].task(*database);
	}

	void WaitForParseStart()
	{
		ASSERT_EQ(parseStarted.get_future().wait_for(std::chrono::seconds(10)), std::future_status::ready);
	}

	void DestroyController()
	{
		controller.reset();
		di.reset();
	}

	void ReleaseControllerDependencies()
	{
		m_Settings.reset();
		m_CollectionProvider.reset();
		m_FilterProvider.reset();
	}

	static void DeliverQueuedResults()
	{
		QCoreApplication::sendPostedEvents();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
};

TEST_F(AnnotationControllerTest, BookLookupFinishedAfterDestruction)
{
	controller->SetCurrentBookId(bookId, true);
	ASSERT_EQ(tasks.size(), 1);

	DestroyController();
	RunDatabaseTask(0)(0);
}

TEST_F(AnnotationControllerTest, ArchiveParseFinishedAfterDestruction)
{
	controller->SetCurrentBookId(bookId, true);
	ASSERT_EQ(tasks.size(), 1);
	RunDatabaseTask(0)(0);
	WaitForParseStart();

	DestroyController();
	DeliverQueuedResults();
}

TEST_F(AnnotationControllerTest, DatabaseReadFinishedAfterDestruction)
{
	controller->SetNavigationMode(NavigationMode::Authors);
	controller->SetCurrentBookId(bookId, true);
	ASSERT_EQ(tasks.size(), 1);
	RunDatabaseTask(0)(0);
	ASSERT_EQ(tasks.size(), 2);
	WaitForParseStart();

	DestroyController();
	ReleaseControllerDependencies();
	RunDatabaseTask(1)(0);
	ASSERT_EQ(writableTasks.size(), 1);

	DeliverQueuedResults();
	tasks.clear();

	testing::StrictMock<MockDatabaseWritable> historyDatabase;
	EXPECT_CALL(historyDatabase, CreateTransaction).WillOnce([]() -> std::unique_ptr<DB::ITransaction> {
		auto transaction = std::make_unique<testing::StrictMock<MockTransaction>>();
		EXPECT_CALL(*transaction, CreateCommand(testing::HasSubstr("INSERT OR REPLACE INTO tmp.History"))).WillOnce([]() -> std::unique_ptr<DB::ICommand> {
			return std::make_unique<testing::NiceMock<MockCommand>>();
		});
		EXPECT_CALL(*transaction, Commit).WillOnce(testing::Return(true));
		return transaction;
	});
	writableTasks.front().task(historyDatabase)(0);
}

TEST_F(AnnotationControllerTest, ArchiveParserDoesNotKeepTheLogicFactory)
{
	auto                logicFactory = di->Resolve<ILogicFactory>();
	const std::weak_ptr logicFactoryWeak { logicFactory };
	const auto          parser = logicFactory->CreateArchiveParser();
	logicFactory.reset();

	DestroyController();
	EXPECT_TRUE(logicFactoryWeak.expired());
}

TEST_F(AnnotationControllerTest, DestructionWaitsForTheArchiveTask)
{
	std::promise<void> taskStarted;
	std::promise<void> release;
	ON_CALL(*m_ProgressController, RegisterObserver).WillByDefault([&taskStarted, released = release.get_future().share()](IProgressController::IObserver*) {
		taskStarted.set_value();
		released.wait();
	});

	controller->SetCurrentBookId(bookId, true);
	ASSERT_EQ(tasks.size(), 1);
	RunDatabaseTask(0)(0);

	const std::jthread releaser([&release] {
		std::this_thread::sleep_for(std::chrono::milliseconds(300));
		release.set_value();
	});
	ASSERT_EQ(taskStarted.get_future().wait_for(std::chrono::seconds(10)), std::future_status::ready);
	DestroyController();
}

} // namespace
