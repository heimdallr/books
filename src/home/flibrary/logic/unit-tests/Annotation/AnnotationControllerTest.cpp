#include <future>
#include <mutex>
#include <thread>

#include <QCoreApplication>
#include <QThread>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "database/interface/ICommand.h"
#include "database/interface/IDatabase.h"
#include "database/interface/IQuery.h"
#include "database/interface/ITransaction.h"

#include "interface/constants/Enums.h"
#include "interface/logic/IAnnotationController.h"
#include "interface/logic/ILogicFactory.h"

#include "database/mock/MockCommand.h"
#include "database/mock/MockDatabase.h"
#include "database/mock/MockTransaction.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockFilterProvider.h"
#include "mock/logic/MockProgressController.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"

#include "di.h"

namespace {

using namespace HomeCompa::DB::Test;
using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;
using namespace HomeCompa;

struct AnnotationControllerTest : testing::Test
{
	CollectionTest collection;

	std::shared_ptr<testing::NiceMock<MockSettings>>           settings { std::make_shared<testing::NiceMock<MockSettings>>() };
	std::shared_ptr<testing::NiceMock<MockCollectionProvider>> collectionProvider { std::make_shared<testing::NiceMock<MockCollectionProvider>>() };
	std::shared_ptr<testing::NiceMock<MockDatabaseProvider>>   databaseProvider { std::make_shared<testing::NiceMock<MockDatabaseProvider>>() };
	std::shared_ptr<testing::NiceMock<MockFilterProvider>>     filterProvider { std::make_shared<testing::NiceMock<MockFilterProvider>>() };
	std::shared_ptr<testing::NiceMock<MockProgressController>> progressController { std::make_shared<testing::NiceMock<MockProgressController>>() };

	std::vector<IDatabaseProvider::Task<DB::IDatabase>>         tasks;
	std::vector<IDatabaseProvider::Task<DB::IDatabaseWritable>> writableTasks;

	std::unique_ptr<DB::IDatabase> database { CreateDatabase<DB::IDatabase>() };
	QString                        bookId;

	std::promise<void> parseStarted;
	std::once_flag     parseStartedFlag;

	std::unique_ptr<DI> di { std::make_unique<DI>([this](Hypodermic::ContainerBuilder& builder, Hypodermic::Container& /*container*/) {
		builder.registerInstance(settings).as<ISettings>();
		builder.registerInstance(collectionProvider).as<ICollectionProvider>();
		builder.registerInstance(databaseProvider).as<IDatabaseProvider>();
		builder.registerInstance(filterProvider).as<IFilterProvider>();
		builder.registerInstance(progressController).as<IProgressController>();
	}) };

	std::shared_ptr<IAnnotationController> controller;

	void SetUp() override
	{
		ON_CALL(*collectionProvider, ActiveCollectionExists).WillByDefault(testing::Return(true));
		ON_CALL(testing::Const(*collectionProvider), GetActiveCollection()).WillByDefault([this]() -> const Collection& {
			if (QThread::currentThread() != QCoreApplication::instance()->thread())
				std::call_once(parseStartedFlag, [this] {
					parseStarted.set_value();
				});
			return collection;
		});
		ON_CALL(*databaseProvider, Execute).WillByDefault([this](IDatabaseProvider::Task<DB::IDatabase>&& task, int) {
			tasks.emplace_back(std::move(task));
			return tasks.size();
		});
		ON_CALL(*databaseProvider, ExecuteWritable).WillByDefault([this](IDatabaseProvider::Task<DB::IDatabaseWritable>&& task, int) {
			writableTasks.emplace_back(std::move(task));
			return writableTasks.size();
		});

		const auto query = database->CreateQuery("select BookID from Books");
		query->Execute();
		ASSERT_FALSE(query->Eof());
		bookId = QString::number(query->Get<long long>(0));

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
		settings.reset();
		collectionProvider.reset();
		filterProvider.reset();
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
	auto                                     logicFactory = di->Resolve<ILogicFactory>();
	const std::weak_ptr<const ILogicFactory> logicFactoryRef { logicFactory };
	const auto                               parser = logicFactory->CreateArchiveParser();
	logicFactory.reset();

	DestroyController();
	EXPECT_TRUE(logicFactoryRef.expired());
}

TEST_F(AnnotationControllerTest, DestructionWaitsForTheArchiveTask)
{
	std::promise<void> taskStarted;
	std::promise<void> release;
	ON_CALL(*progressController, RegisterObserver).WillByDefault([&taskStarted, released = release.get_future().share()](IProgressController::IObserver*) {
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
