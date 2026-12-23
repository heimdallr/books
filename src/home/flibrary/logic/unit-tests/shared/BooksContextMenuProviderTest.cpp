#include <QEventLoop>
#include <QMimeData>

#include <mock/util/MockExecutor.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "database/interface/ITransaction.h"

#include "interface/constants/ModelRole.h"
#include "interface/constants/ProductConstant.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/logic/IBooksContextMenuProvider.h"
#include "interface/logic/IDataItemFactory.h"

#include "logic/di_logic.h"
#include "mock/common/MockAbstractItemModel.h"
#include "mock/logic/MockBooksExtractor.h"
#include "mock/logic/MockCollectionCleaner.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDataProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockGroupController.h"
#include "mock/logic/MockInpxGenerator.h"
#include "mock/logic/MockLogicFactory.h"
#include "mock/logic/MockProgressController.h"
#include "mock/logic/MockReaderController.h"
#include "mock/logic/MockScriptController.h"
#include "mock/ui/MockClipboard.h"
#include "mock/ui/MockUiFactory.h"
#include "mock/util/MockBookHasher.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/book.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;
using namespace HomeCompa;

using Options = ITreeViewController::RequestContextMenuOptions;

struct BooksContextMenuProviderTest : testing::Test
{
#define BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEMS_X_MACRO        \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(CollectionProvider) \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(BookInfoProvider)   \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(DatabaseProvider)   \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(GroupController)    \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(LogicFactory)       \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(ProgressController) \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(ReaderController)   \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(ScriptController)   \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(UiFactory)          \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(Clipboard)          \
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(Settings)

#define BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
#undef BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM

	testing::StrictMock<MockAbstractItemModel> model;

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEMS_X_MACRO
#undef BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEM
	} };

#undef BOOK_CONTEXT_MENU_PROVIDER_TEST_MOCK_ITEMS_X_MACRO

	std::shared_ptr<DB::IDatabaseWritable> databaseWritable { CreateDatabase<DB::IDatabaseWritable>() };
	std::shared_ptr<DB::IDatabase>         database { CreateDatabase<DB::IDatabase>() };
	CollectionContent                      collectionContent { GetCollectionContent(*database) };

	std::shared_ptr<IBooksContextMenuProvider> provider;

	void SetUp() override
	{
		EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::LOCALE_KEY }, testing::Matcher<const QVariant&>(testing::_))).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(QString { "en" }));
		EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::PREFER_USER_RATE_STAR_SYMBOL_KEY }, testing::Matcher<const QVariant&>(QVariant::fromValue(Constant::Settings::STAR_SYMBOL_DEFAULT))))
			.WillOnce(testing::Return(Constant::Settings::STAR_SYMBOL_DEFAULT));
		provider = di.Resolve<IBooksContextMenuProvider>();
		ASSERT_TRUE(!!provider);
	}

	void TestCheck(IDataItem::Ptr&& menuItem, const int checkRole)
	{
		EXPECT_CALL(model, setData).WillOnce([&](const QModelIndex& index, const QVariant&, const int role) {
			EXPECT_FALSE(index.isValid());
			EXPECT_EQ(role, checkRole);
			return true;
		});

		QEventLoop eventLoop;
		bool       called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
			eventLoop.exit();
		});
		eventLoop.exec();

		EXPECT_TRUE(called);
	}

	void TestSend(const IDataItem::Ptr& menuItem, const std::function<void(testing::StrictMock<MockBooksExtractor>&)>& bookExtractorPreparer, const bool skipEmptyFolder = false)
	{
		EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::EXPORT_TEMPLATE_KEY }, testing::Matcher<const QVariant&>(testing::_)))
			.Times(testing::AnyNumber())
			.WillRepeatedly([](const auto&, const QVariant& defaultValue) {
				return defaultValue;
			});
		if (!skipEmptyFolder)
		{
			EXPECT_CALL(*m_UiFactory, GetExistingDirectory).WillOnce(testing::Return(QString {}));
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}

		Util::ExtractedBooks extractedBooks {
			Util::ExtractedBook { .id = collectionContent.bookId, .file = "file.fb2" }
		};

		const auto test = [&](const QMessageBox::ButtonRole buttonRole) {
			EXPECT_CALL(*m_UiFactory, GetExistingDirectory).WillOnce(testing::Return(QString { "folder" }));
			EXPECT_CALL(*m_LogicFactory, GetExtractedBooks).WillOnce(testing::Return(extractedBooks));

			const auto fillTemplateConverter = std::make_shared<testing::StrictMock<MockFillTemplateConverter>>();
			EXPECT_CALL(*fillTemplateConverter, Fill).Times(static_cast<int>(extractedBooks.size()));
			EXPECT_CALL(*m_LogicFactory, CreateFillTemplateConverter).WillOnce(testing::Return(fillTemplateConverter));

			if (buttonRole != QMessageBox::RejectRole)
			{
				const auto booksExtractor = std::make_shared<testing::StrictMock<MockBooksExtractor>>();
				bookExtractorPreparer(*booksExtractor);
				EXPECT_CALL(*m_LogicFactory, CreateBooksExtractor).WillOnce(testing::Return(booksExtractor));
			}
			EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));

			if (extractedBooks.size() > 1)
				EXPECT_CALL(*m_UiFactory, ShowCustomDialog).WillOnce(testing::Return(buttonRole));

			bool called = false;
			this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		};

		test(QMessageBox::ButtonRole::NoRole);

		extractedBooks.emplace_back(Util::ExtractedBook { .id = collectionContent.bookId, .file = "file.fb2" });
		for (const auto buttonRole : { QMessageBox::AcceptRole, QMessageBox::DestructiveRole, QMessageBox::NoRole, QMessageBox::RejectRole })
			test(buttonRole);
	}

	void TestGroup(IDataItem::Ptr&& menuItem, const int groupId)
	{
		menuItem->SetData(QString::number(groupId), MenuItem::Column::Parameter);
		EXPECT_CALL(model, data).WillOnce(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData(testing::_, testing::_, Role::Selected)).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});

		EXPECT_CALL(*m_LogicFactory, CreateGroupController).WillOnce(testing::Return(m_GroupController));

		bool called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});

		EXPECT_TRUE(called);
	}

	void TestStub(IDataItem::Ptr&& menuItem)
	{
		QEventLoop eventLoop;
		bool       called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
			eventLoop.exit();
		});
		eventLoop.exec();
		EXPECT_TRUE(called);
	}
};

namespace GroupMenu {

struct BooksContextMenuProviderTest0
    : BooksContextMenuProviderTest
    , testing::WithParamInterface<size_t>
{
	const std::vector<long long> parameters { -1, collectionContent.bookId, collectionContent.authorId, collectionContent.seriesId, collectionContent.keywordId };
};

INSTANTIATE_TEST_SUITE_P(BooksContextMenuProviderTests0, BooksContextMenuProviderTest0, testing::Range(size_t { 0 }, size_t { 5 }));

TEST_P(BooksContextMenuProviderTest0, GroupMenu)
{
	const auto tr = databaseWritable->CreateTransaction();
	tr->CreateCommand("insert into Groups_User(GroupID, Title) values(1, 'GroupTitle')")->Execute();
	if (const auto& parameter = parameters[GetParam()]; parameter > 0)
		tr->CreateCommand("insert into Groups_List_User(GroupID, ObjectID) values(1, ?)")->Execute(parameter);
	tr->Commit();

	IScriptController::Scripts scripts;
	EXPECT_CALL(*this->m_ScriptController, GetScripts).WillOnce(testing::ReturnRef(scripts));
	EXPECT_CALL(*this->m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
		task.task (*this->database)(0);
		return 0;
	});

	const auto index = this->model.CreateIndex(0, 0);
	EXPECT_CALL(this->model, data(testing::_, Role::Id)).WillOnce(testing::Return(collectionContent.bookId));
	EXPECT_CALL(this->model, data(testing::_, Role::Type)).WillOnce(testing::Return(QVariant::fromValue(ItemType::Books)));
	EXPECT_CALL(this->model, data(testing::_, Role::IsRemoved)).WillOnce(testing::Return(false));

	bool       called = false;
	const auto test   = [&] {
		this->provider->Request(index, Options::None, [&](const IDataItem::Ptr& /*menuItem*/, const std::set<QString>& /*ids*/) {
			called = true;
		});
	};
	EXPECT_NO_THROW(test());
	EXPECT_TRUE(called);
}

} // namespace GroupMenu

namespace TreeMenu {

struct BooksContextMenuProviderTest1
    : BooksContextMenuProviderTest
    , testing::WithParamInterface<Options>
{
};

INSTANTIATE_TEST_SUITE_P(
	BooksContextMenuProviderTests1,
	BooksContextMenuProviderTest1,
	testing::Values(Options::None, Options::HasCollapsed, Options::HasExpanded, Options::HasCollapsed | Options::HasExpanded, Options::NodeCollapsed, Options::NodeExpanded)
);

TEST_P(BooksContextMenuProviderTest1, AddTreeMenuItems)
{
	const auto options = GetParam();

	const auto itemFactory = di.Resolve<IDataItemFactory>();
	const auto menuRoot    = itemFactory->CreateMenuItem();
	EXPECT_NO_THROW(provider->AddTreeMenuItems(menuRoot, options));

	const auto findItem = [&](const int actionId) {
		return menuRoot->FindChild([&](const IDataItem& item) {
			return item.GetData(MenuItem::Column::Id).toInt() == actionId;
		});
	};

	const auto collapse    = findItem(BooksMenuAction::Collapse);
	const auto expand      = findItem(BooksMenuAction::Expand);
	const auto collapseAll = findItem(BooksMenuAction::CollapseAll);
	const auto expandAll   = findItem(BooksMenuAction::ExpandAll);

	EXPECT_EQ(!!collapse, !!(options & Options::NodeExpanded));
	EXPECT_EQ(!!expand, !!(options & Options::NodeCollapsed));

	ASSERT_TRUE(!!collapseAll);
	EXPECT_EQ(collapseAll->GetData(MenuItem::Column::Enabled), !!(options & Options::HasExpanded) ? "true" : "false");

	ASSERT_TRUE(!!expandAll);
	EXPECT_EQ(expandAll->GetData(MenuItem::Column::Enabled), !!(options & Options::HasCollapsed) ? "true" : "false");
}

} // namespace TreeMenu

namespace OnContextMenuTriggeredTest {

constexpr std::array ALL_MENU_ACTIONS = {
#define MENU_ACTION_ITEM(NAME) static_cast<int>(GroupsMenuAction::NAME),
	GROUPS_MENU_ACTION_ITEMS_X_MACRO
#undef MENU_ACTION_ITEM
#define MENU_ACTION_ITEM(NAME) static_cast<int>(BooksMenuAction::NAME),
		BOOKS_MENU_ACTION_ITEMS_X_MACRO
#undef MENU_ACTION_ITEM
};

template <int A>
using ActionTag = std::integral_constant<int, A>;

template <std::size_t... Is>
auto MakeOptionsTypes(std::index_sequence<Is...>)
{
	return testing::Types<ActionTag<ALL_MENU_ACTIONS[Is]>...> {};
}

using ActionsTypes = decltype(MakeOptionsTypes(std::make_index_sequence<ALL_MENU_ACTIONS.size()> {}));

struct NameGenerator
{
	template <typename T>
	static constexpr std::string GetName(int)
	{
#define MENU_ACTION_ITEM(NAME) if constexpr (T::value == GroupsMenuAction::NAME) return #NAME;
		GROUPS_MENU_ACTION_ITEMS_X_MACRO
#undef MENU_ACTION_ITEM
#define MENU_ACTION_ITEM(NAME) if constexpr (T::value == BooksMenuAction::NAME) return #NAME;
		BOOKS_MENU_ACTION_ITEMS_X_MACRO
#undef MENU_ACTION_ITEM
	}
};

template <typename T>
struct BooksContextMenuProviderTest2 : BooksContextMenuProviderTest
{
	static void Test(const IDataItem::Ptr&) = delete;
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<GroupsMenuAction::AddToNewGroup>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_GroupController, AddToGroup).WillOnce([](const IGroupController::Id id, IGroupController::Ids, const IGroupController::Callback& callback) {
			EXPECT_EQ(id, -1);
			callback(0);
		});
		TestGroup(std::move(menuItem), -1);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<GroupsMenuAction::AddToGroup>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_GroupController, AddToGroup).WillOnce([](const IGroupController::Id id, IGroupController::Ids, const IGroupController::Callback& callback) {
			EXPECT_EQ(id, 42);
			callback(0);
		});
		TestGroup(std::move(menuItem), 42);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<GroupsMenuAction::MoveToNewGroup>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_GroupController, MoveToGroup).WillOnce([](const IGroupController::Id id, IGroupController::Ids, const IGroupController::Callback& callback) {
			EXPECT_EQ(id, -1);
			callback(0);
		});
		TestGroup(std::move(menuItem), -1);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<GroupsMenuAction::MoveToGroup>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_GroupController, MoveToGroup).WillOnce([](const IGroupController::Id id, IGroupController::Ids, const IGroupController::Callback& callback) {
			EXPECT_EQ(id, 17);
			callback(0);
		});
		TestGroup(std::move(menuItem), 17);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<GroupsMenuAction::RemoveFromGroup>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_GroupController, RemoveFromGroup).WillOnce([](const IGroupController::Id id, IGroupController::Ids, const IGroupController::Callback& callback) {
			EXPECT_EQ(id, 100500);
			callback(0);
		});
		TestGroup(std::move(menuItem), 100500);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<GroupsMenuAction::RemoveFromAllGroups>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_GroupController, RemoveFromGroup).WillOnce([](const IGroupController::Id id, IGroupController::Ids, const IGroupController::Callback& callback) {
			EXPECT_EQ(id, -1);
			callback(0);
		});
		TestGroup(std::move(menuItem), -1);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::ReadBook>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(model, data).WillOnce(testing::Return(collectionContent.bookId));
		EXPECT_CALL(*m_ReaderController, Read(collectionContent.bookId));

		QEventLoop eventLoop;
		bool       called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
			eventLoop.exit();
		});
		eventLoop.exec();

		EXPECT_TRUE(called);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::RemoveBook>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_BookInfoProvider, RequestBooks(true));
		EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).WillOnce([this](auto&& task, int) {
			auto result = task.task(*databaseWritable);
			result(0);
			return 0;
		});
		EXPECT_CALL(model, data).WillOnce(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});
		bool called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});

		EXPECT_TRUE(called);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::RemoveBookFromArchive>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No));

		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			FAIL();
		});

		EXPECT_CALL(*m_UiFactory, ShowQuestion).Times(3).WillRepeatedly(testing::Return(QMessageBox::Yes));
		EXPECT_CALL(model, setData).WillOnce([](const QModelIndex&, const QVariant&, const int role) {
			EXPECT_EQ(role, Role::Selected);
			return true;
		});
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			FAIL();
		});

		const auto collectionCleaner = std::make_shared<testing::StrictMock<MockCollectionCleaner>>();
		EXPECT_CALL(*m_LogicFactory, CreateCollectionCleaner).Times(2).WillRepeatedly(testing::Return(collectionCleaner));
		EXPECT_CALL(*collectionCleaner, RemovePermanently)
			.WillOnce([](const Util::Remove::Books& /*books*/, const ICollectionCleaner::Callback& callback) {
				callback(false);
			})
			.WillOnce([](const Util::Remove::Books& /*books*/, const ICollectionCleaner::Callback& callback) {
				callback(true);
			});

		EXPECT_CALL(model, data(testing::_, Role::Id)).Times(2).WillRepeatedly(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, data(testing::_, Role::Folder)).Times(2).WillRepeatedly(testing::Return(QString { "folder" }));
		EXPECT_CALL(model, data(testing::_, Role::FileName)).Times(2).WillRepeatedly(testing::Return(QString { "100500.fb2" }));
		EXPECT_CALL(model, setData).Times(2).WillRepeatedly([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});

		int called = 0;
		provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			++called;
		});
		EXPECT_CALL(*m_UiFactory, ShowInfo);
		provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			++called;
		});

		EXPECT_EQ(called, 2);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::UndoRemoveBook>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_BookInfoProvider, RequestBooks(true));
		EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).WillOnce([this](auto&& task, int) {
			auto result = task.task(*databaseWritable);
			result(0);
			return 0;
		});
		EXPECT_CALL(model, data).WillOnce(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});
		bool called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});

		EXPECT_TRUE(called);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SetUserRate>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		menuItem->SetData("4", MenuItem::Column::Parameter);
		EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).WillOnce([this](auto&& task, int) {
			auto result = task.task(*databaseWritable);
			result(0);
			return 0;
		});
		EXPECT_CALL(model, data).WillOnce(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData)
			.WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
				EXPECT_EQ(role, Role::Selected);
				value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
				return true;
			})
			.WillOnce([](const QModelIndex&, const QVariant&, const int role) {
				EXPECT_EQ(role, Role::SetForIds);
				return true;
			});

		bool called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});

		EXPECT_TRUE(called);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::CheckAll>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestCheck(std::move(menuItem), Role::CheckAll);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::UncheckAll>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestCheck(std::move(menuItem), Role::UncheckAll);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::InvertCheck>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestCheck(std::move(menuItem), Role::InvertCheck);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::Collapse>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestStub(std::move(menuItem));
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::Expand>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestStub(std::move(menuItem));
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::CollapseAll>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestStub(std::move(menuItem));
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::ExpandAll>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		TestStub(std::move(menuItem));
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SendAsArchive>> : BooksContextMenuProviderTest
{
	void Test(const IDataItem::Ptr& menuItem)
	{
		TestSend(menuItem, [](auto& booksExtractor) {
			EXPECT_CALL(booksExtractor, ExtractAsArchives).WillOnce([](QString /*folder*/, const QString& /*parameter*/, const Util::ExtractedBooks& /*books*/, const IBooksExtractor::Callback& callback) {
				callback(false);
			});
		});
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SendAsIs>> : BooksContextMenuProviderTest
{
	void Test(const IDataItem::Ptr& menuItem)
	{
		TestSend(menuItem, [](auto& booksExtractor) {
			EXPECT_CALL(booksExtractor, ExtractAsIs).WillOnce([](QString /*folder*/, const QString& /*parameter*/, const Util::ExtractedBooks& /*books*/, const IBooksExtractor::Callback& callback) {
				callback(false);
			});
		});
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SendUnpack>> : BooksContextMenuProviderTest
{
	void Test(const IDataItem::Ptr& menuItem)
	{
		TestSend(menuItem, [](auto& booksExtractor) {
			EXPECT_CALL(booksExtractor, ExtractUnpack).WillOnce([](QString /*folder*/, const QString& /*parameter*/, const Util::ExtractedBooks& /*books*/, const IBooksExtractor::Callback& callback) {
				callback(false);
			});
		});
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SendAsInpxCollection>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		{
			EXPECT_CALL(model, setData).WillOnce([](const QModelIndex&, const QVariant&, const int role) {
				EXPECT_EQ(role, Role::Selected);
				return true;
			});
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}

		EXPECT_CALL(*m_UiFactory, GetSaveFileName).WillOnce(testing::Return(QString {})).WillOnce(testing::Return(QString { "file.inpx" }));
		EXPECT_CALL(model, data).Times(4).WillRepeatedly(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData).Times(2).WillRepeatedly([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});
		{
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}
		{
			const auto inpxGenerator = std::make_shared<testing::StrictMock<MockInpxGenerator>>();
			EXPECT_CALL(*inpxGenerator, ExtractAsInpxCollection).WillOnce([](QString, const std::vector<QString>&, const IBookInfoProvider&, const IInpxGenerator::Callback& callback) {
				callback(false);
			});
			EXPECT_CALL(*m_LogicFactory, CreateInpxGenerator).WillOnce(testing::Return(inpxGenerator));
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SendAsInpxFile>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_UiFactory, GetSaveFileName).WillOnce(testing::Return(QString { "file.inpx" }));
		EXPECT_CALL(model, data).WillOnce(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});
		const auto inpxGenerator = std::make_shared<testing::StrictMock<MockInpxGenerator>>();
		EXPECT_CALL(*inpxGenerator, GenerateInpx(testing::_, testing::_, testing::_, testing::_))
			.WillOnce([](QString, const std::vector<QString>&, const IBookInfoProvider&, const IInpxGenerator::Callback& callback) {
				callback(false);
			});
		EXPECT_CALL(*m_LogicFactory, CreateInpxGenerator).WillOnce(testing::Return(inpxGenerator));
		bool called = false;
		provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});
		EXPECT_TRUE(called);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::SendAsScript>> : BooksContextMenuProviderTest
{
	void Test(const IDataItem::Ptr& menuItem)
	{
		menuItem->SetData("script command id", MenuItem::Column::Parameter);
		EXPECT_CALL(*m_ScriptController, GetCommands(testing::Matcher<const QString&>(testing::_)))
			.WillRepeatedly(
				testing::Return(
					IScriptController::Commands { IScriptController::Command { .args = IScriptController::s_commandMacros[static_cast<size_t>(IScriptController::Macro::UserDestinationFolder)].second } }
				)
			);
		TestSend(
			menuItem,
			[](auto& booksExtractor) {
				EXPECT_CALL(booksExtractor, ExtractAsScript).WillOnce([](QString /*folder*/, const QString& /*parameter*/, const Util::ExtractedBooks& /*books*/, const IBooksExtractor::Callback& callback) {
					callback(false);
				});
			},
			true
		);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::ChangeLanguage>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		menuItem->SetData("ja", MenuItem::Column::Parameter);
		{
			EXPECT_CALL(model, setData).WillOnce([](const QModelIndex&, const QVariant&, const int role) {
				EXPECT_EQ(role, Role::Selected);
				return true;
			});
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}

		EXPECT_CALL(model, data).Times(3).WillRepeatedly(testing::Return(collectionContent.bookId));
		EXPECT_CALL(model, setData(testing::_, testing::_, Role::Selected)).Times(3).WillRepeatedly([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});
		EXPECT_CALL(*m_UiFactory, ShowQuestion).WillOnce(testing::Return(QMessageBox::No)).WillOnce(testing::Return(QMessageBox::Yes));
		{
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}
		{
			EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).WillOnce([this](auto&& task, int) {
				auto result = task.task(*databaseWritable);
				result(0);
				return 0;
			});
			EXPECT_CALL(model, setData(testing::_, testing::_, Role::SetForIds)).WillOnce(testing::Return(true));
			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::HashCalculate>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(model, data).Times(testing::AnyNumber()).WillRepeatedly([this](const QModelIndex&, const int role) {
			switch (role)
			{
				case Role::Id:
					return QVariant::fromValue(collectionContent.bookId);
				case Role::Folder:
					return QVariant { QString { "folder" } };
				case Role::FileName:
					return QVariant { QString { "file.fb2" } };
				default:
					break;
			}
			EXPECT_TRUE(false);
			return QVariant {};
		});
		EXPECT_CALL(model, setData(testing::_, testing::_, Role::Selected)).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
			EXPECT_EQ(role, Role::Selected);
			value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
			return true;
		});

		auto executor = std::make_unique<testing::StrictMock<Util::Test::MockExecutor>>();
		EXPECT_CALL(*executor, DoExecute).WillOnce([](Util::IExecutor::Task&& task, int /*priority*/, bool /*displace*/) {
			Util::IExecutor::ThreadContext ctx;
			task.task(ctx)(0);
			return 0;
		});
		EXPECT_CALL(*m_LogicFactory, GetExecutor).WillOnce(testing::Return(std::move(executor)));
		EXPECT_CALL(*m_UiFactory, CreateClipboard).WillOnce(testing::Return(m_Clipboard));
		EXPECT_CALL(*m_Clipboard, SetMimeData);

		auto bookHasher = std::make_shared<testing::StrictMock<Util::Test::MockBookHasher>>();
		EXPECT_CALL(*bookHasher, GetHash(testing::Matcher<const QString&>(testing::_), testing::_, testing::_)).WillOnce(testing::Return(Util::BookHashItem { .folder = "folder", .file = "file.fb2" }));
		EXPECT_CALL(*bookHasher, Serialize).WillOnce(testing::Return(QByteArray {}));
		EXPECT_CALL(*m_LogicFactory, CreateBookHasher).WillOnce(testing::Return(std::move(bookHasher)));

		CollectionTest collection;
		EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).WillOnce(testing::ReturnRef(collection));

		bool called = false;
		provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});
		EXPECT_TRUE(called);
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::HashCompare>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(model, data).Times(testing::AnyNumber()).WillRepeatedly([this](const QModelIndex&, const int role) {
			switch (role)
			{
				case Role::Id:
					return QVariant::fromValue(collectionContent.bookId);
				case Role::Folder:
					return QVariant { QString { "folder" } };
				case Role::FileName:
					return QVariant { QString { "file.fb2" } };
				default:
					break;
			}
			EXPECT_TRUE(false);
			return QVariant {};
		});
		CollectionTest collection;
		EXPECT_CALL(testing::Const(*m_CollectionProvider), GetActiveCollection()).Times(2).WillRepeatedly(testing::ReturnRef(collection));

		{
			EXPECT_CALL(model, setData(testing::_, testing::_, Role::Selected)).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
				EXPECT_EQ(role, Role::Selected);
				value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
				value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
				return true;
			});

			auto executor = std::make_unique<testing::StrictMock<Util::Test::MockExecutor>>();
			EXPECT_CALL(*executor, DoExecute).WillOnce([](Util::IExecutor::Task&& task, int /*priority*/, bool /*displace*/) {
				Util::IExecutor::ThreadContext ctx;
				task.task(ctx)(0);
				return 0;
			});
			EXPECT_CALL(*m_LogicFactory, GetExecutor).WillOnce(testing::Return(std::move(executor)));

			auto bookHasher = std::make_shared<testing::StrictMock<Util::Test::MockBookHasher>>();
			EXPECT_CALL(*bookHasher, GetHash(testing::Matcher<const QString&>(testing::_), testing::_, testing::_))
				.Times(2)
				.WillRepeatedly(testing::Return(Util::BookHashItem { .folder = "folder", .file = "file.fb2" }));
			EXPECT_CALL(*bookHasher, Compare).WillOnce(testing::Return(QStringList {}));
			EXPECT_CALL(*m_LogicFactory, CreateBookHasher).WillOnce(testing::Return(std::move(bookHasher)));

			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, menuItem, [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}
		{
			EXPECT_CALL(model, setData(testing::_, testing::_, Role::Selected)).WillOnce([this](const QModelIndex&, const QVariant& value, const int role) {
				EXPECT_EQ(role, Role::Selected);
				value.value<SelectedRequest>().result->append(model.CreateIndex(0, 0));
				return true;
			});

			auto executor = std::make_unique<testing::StrictMock<Util::Test::MockExecutor>>();
			EXPECT_CALL(*executor, DoExecute).WillOnce([](Util::IExecutor::Task&& task, int /*priority*/, bool /*displace*/) {
				Util::IExecutor::ThreadContext ctx;
				task.task(ctx)(0);
				return 0;
			});
			EXPECT_CALL(*m_LogicFactory, GetExecutor).WillOnce(testing::Return(std::move(executor)));

			auto bookHasher = std::make_shared<testing::StrictMock<Util::Test::MockBookHasher>>();
			EXPECT_CALL(*bookHasher, GetHash(testing::Matcher<const QString&>(testing::_), testing::_, testing::_)).WillOnce(testing::Return(Util::BookHashItem { .folder = "folder", .file = "file.fb2" }));
			EXPECT_CALL(*bookHasher, Deserialize).WillOnce(testing::Return(Util::BookHashItem { .folder = "folder", .file = "file.fb2", .cover = { .hash = "hash" } }));
			EXPECT_CALL(*bookHasher, Compare).WillOnce(testing::Return(QStringList {}));
			EXPECT_CALL(*m_LogicFactory, CreateBookHasher).WillOnce(testing::Return(std::move(bookHasher)));

			EXPECT_CALL(*m_UiFactory, CreateClipboard).WillOnce(testing::Return(m_Clipboard));
			auto mimeData = std::make_unique<QMimeData>();
			mimeData->setData(Constant::BOOK_HASH_MIME_DATA_TYPE, QByteArray {});
			EXPECT_CALL(*m_Clipboard, GetMimeData).WillOnce(testing::Return(mimeData.get()));

			bool called = false;
			provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
				called = true;
			});
			EXPECT_TRUE(called);
		}
	}
};

template <>
struct BooksContextMenuProviderTest2<ActionTag<BooksMenuAction::ClearHistory>> : BooksContextMenuProviderTest
{
	void Test(IDataItem::Ptr&& menuItem)
	{
		EXPECT_CALL(*m_DatabaseProvider, ExecuteWritable).WillOnce([this](auto&& task, int) {
			auto result = task.task(*databaseWritable);
			result(0);
			return 0;
		});

		EXPECT_CALL(*m_Settings, Get(QString { "Preferences/Books/KeepHistory" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return("History"));
		EXPECT_CALL(*m_BookInfoProvider, RequestBooks);

		bool called = false;
		this->provider->OnContextMenuTriggered(&model, model.CreateIndex(0, 0), {}, std::move(menuItem), [&](const IDataItem::Ptr& /*item*/, const std::set<QString>& /*ids*/) {
			called = true;
		});

		EXPECT_TRUE(called);
	}
};

TYPED_TEST_SUITE(BooksContextMenuProviderTest2, ActionsTypes, NameGenerator);

TYPED_TEST(BooksContextMenuProviderTest2, OnContextMenuTriggered)
{
	const auto itemFactory = this->di.template Resolve<IDataItemFactory>();
	auto       menuItem    = itemFactory->CreateMenuItem();
	menuItem->SetData(QString::number(TypeParam::value), MenuItem::Column::Id);
	EXPECT_NO_THROW(this->Test(std::move(menuItem)));
}

} // namespace OnContextMenuTriggeredTest

namespace Request {

template <typename T, auto Val>
struct TypeAndParam
{
	using Type                  = T;
	static constexpr auto value = Val;
};

template <typename T, auto... Vals>
using ExpandForType = testing::Types<TypeAndParam<T, Vals>...>;

template <typename... Lists>
struct ConcatTestingTypes;

template <>
struct ConcatTestingTypes<>
{
	using Type = testing::Types<>;
};

template <typename... Ts>
struct ConcatTestingTypes<testing::Types<Ts...>>
{
	using Type = testing::Types<Ts...>;
};

template <typename... Ts1, typename... Ts2, typename... Rest>
struct ConcatTestingTypes<testing::Types<Ts1...>, testing::Types<Ts2...>, Rest...>
{
	using Type = ConcatTestingTypes<testing::Types<Ts1..., Ts2...>, Rest...>::Type;
};

template <typename TypeList, auto... Vals>
struct CartesianProduct;

template <typename... Ts, auto... Vals>
struct CartesianProduct<testing::Types<Ts...>, Vals...>
{
	using Type = ConcatTestingTypes<ExpandForType<Ts, Vals...>...>::Type;
};

constexpr std::array ALL_OPTIONS = { Options::None,
#define REQUEST_CONTEXT_MENU_ITEM(NAME, SHIFT) Options::NAME,
                                     REQUEST_CONTEXT_MENU_ITEMS_X_MACRO
#undef REQUEST_CONTEXT_MENU_ITEM
};

template <Options O>
using OptionsTag = std::integral_constant<Options, O>;

template <std::size_t... Is>
auto MakeOptionsTypes(std::index_sequence<Is...>)
{
	return testing::Types<OptionsTag<ALL_OPTIONS[Is]>...> {};
}

using OptionsTypes = decltype(MakeOptionsTypes(std::make_index_sequence<ALL_OPTIONS.size()> {}));

struct RequestValue
{
	ItemType itemType;
	bool     removed;
};

using AllRequestCombinations = CartesianProduct<
	OptionsTypes,
	RequestValue { .itemType = ItemType::Navigation, .removed = false },
	RequestValue { .itemType = ItemType::Navigation, .removed = true },
	RequestValue { .itemType = ItemType::Books, .removed = false },
	RequestValue { .itemType = ItemType::Books, .removed = true }>::Type;

struct NameGenerator
{
	template <typename T>
	static constexpr std::string GetName(int)
	{
		using CurrentType  = T::Type;
		std::string result = CurrentType::value == Options::None ? "None" :
#define REQUEST_CONTEXT_MENU_ITEM(NAME, SHIFT) CurrentType::value == Options::NAME ? #NAME :
		                                                         REQUEST_CONTEXT_MENU_ITEMS_X_MACRO
#undef REQUEST_CONTEXT_MENU_ITEM
		                         "Unknown";

		const auto& [itemType, isRemoved] = T::value;
		result.append(itemType == ItemType::Books ? ".Books" : ".Navigation");
		if (isRemoved)
			result.append(".Removed");
		return result;
	}
};

template <typename>
struct BooksContextMenuProviderTest3 : BooksContextMenuProviderTest
{
};

TYPED_TEST_SUITE(BooksContextMenuProviderTest3, AllRequestCombinations, NameGenerator);

TYPED_TEST(BooksContextMenuProviderTest3, Request)
{
	using CurrentType                 = TypeParam::Type;
	const auto& [itemType, isRemoved] = TypeParam::value;

	const auto options = CurrentType::value;
	const auto id      = itemType == ItemType::Books ? this->collectionContent.bookId : this->collectionContent.authorId;

	EXPECT_CALL(this->model, data(testing::_, Role::Id)).WillOnce(testing::Return(id));
	EXPECT_CALL(this->model, data(testing::_, Role::Type)).WillOnce(testing::Return(QVariant::fromValue(itemType)));
	EXPECT_CALL(this->model, data(testing::_, Role::IsRemoved)).WillOnce(testing::Return(isRemoved));

	const auto index = this->model.CreateIndex(0, 0);

	const IScriptController::Scripts scripts {
		IScriptController::Script { .name = "script name 0" },
		IScriptController::Script { .name = "script name 1" },
	};

	EXPECT_CALL(*this->m_ScriptController, GetScripts).WillOnce(testing::ReturnRef(scripts));
	EXPECT_CALL(*this->m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
		task.task (*this->database)(0);
		return 0;
	});

	bool       called = false;
	const auto test   = [&] {
		this->provider->Request(index, options, [&](const IDataItem::Ptr& /*menuItem*/, const std::set<QString>& /*ids*/) {
			called = true;
		});
	};
	EXPECT_NO_THROW(test());
	EXPECT_TRUE(called);
}

} // namespace Request

} // namespace
