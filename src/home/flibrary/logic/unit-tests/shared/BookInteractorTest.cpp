#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "fnd/IsOneOf.h"

#include "database/interface/ICommand.h"
#include "database/interface/IQuery.h"
#include "database/interface/ITransaction.h"

#include "interface/constants/SettingsConstant.h"
#include "interface/logic/IBookInteractor.h"

#include "logic/data/DataItem.h"
#include "logic/di_logic.h"
#include "mock/logic/MockBookExtractor.h"
#include "mock/logic/MockBooksExtractor.h"
#include "mock/logic/MockCollectionProvider.h"
#include "mock/logic/MockDatabaseProvider.h"
#include "mock/logic/MockLogicFactory.h"
#include "mock/logic/MockReaderController.h"
#include "mock/logic/MockScriptController.h"
#include "mock/ui/MockUiFactory.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/database.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Test;
using namespace HomeCompa;

enum class InteractMode : uint8_t
{
#define INTERACT_ITEM(NAME) NAME,
	INTERACT_ITEMS_X_MACRO
#undef INTERACT_ITEM
#define NAVIGATION_MODE_ITEM(NAME) FindWith##NAME,
		NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
		Last
};

template <InteractMode M>
using ModeTag = std::integral_constant<InteractMode, M>;

struct ModeNameGenerator
{
	template <typename T>
	static std::string GetName(int /*index*/)
	{
#define INTERACT_ITEM(NAME) if constexpr (T::value == InteractMode::NAME) return #NAME;
		INTERACT_ITEMS_X_MACRO
#undef INTERACT_ITEM
#define NAVIGATION_MODE_ITEM(NAME) if constexpr (T::value == InteractMode::FindWith##NAME) return "FindWith"#NAME;
		NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
		if constexpr (T::value == InteractMode::Last)
			return "Stub";
	}
};

#define BOOK_INTERACTOR_TEST_MOCK_ITEMS_X_MACRO              \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(Settings)                 \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(CollectionProvider)       \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(DatabaseProvider)         \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(LogicFactory)             \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(BookExtractor)            \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(BooksExtractor)           \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(ReaderController)         \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(ScriptController)         \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(ScriptControllerProvider) \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(FillTemplateConverter)    \
	BOOK_INTERACTOR_TEST_MOCK_ITEM(UiFactory)

struct BookInteractorTestBase : testing::Test
{
#define BOOK_INTERACTOR_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	BOOK_INTERACTOR_TEST_MOCK_ITEMS_X_MACRO
#undef BOOK_INTERACTOR_TEST_MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define BOOK_INTERACTOR_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		BOOK_INTERACTOR_TEST_MOCK_ITEMS_X_MACRO
#undef BOOK_INTERACTOR_TEST_MOCK_ITEM
	} };

	std::shared_ptr<DB::IDatabaseWritable> databaseWritable { CreateDatabase<DB::IDatabaseWritable>() };
	std::shared_ptr<DB::IDatabase>         database { CreateDatabase<DB::IDatabase>() };
	CollectionContent                      collectionContent { GetCollectionContent(*database) };

	std::shared_ptr<IBookInteractor> bookInteractor;

	void SetUp() override
	{
		bookInteractor = di.Resolve<IBookInteractor>();
		ASSERT_TRUE(!!bookInteractor);
	}

	using InteractorInvoker = void (IBookInteractor::*)(long long bookId, const QString& parameters) const;

	void PrepareExtractTest(const bool exportTemplateReady = false) const
	{
		EXPECT_CALL(*m_BookExtractor, GetExtractedBook(QString::number(collectionContent.bookId))).WillOnce([this](const auto&) {
			return Util::ExtractedBook { .id = collectionContent.bookId };
		});
		if (!exportTemplateReady)
		{
			EXPECT_CALL(*m_Settings, Get(QString { Constant::Settings::EXPORT_TEMPLATE_KEY }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return("temp/book.fb"));
		}
		EXPECT_CALL(*m_LogicFactory, CreateFillTemplateConverter).WillOnce(testing::Return(m_FillTemplateConverter));
		EXPECT_CALL(*m_LogicFactory, CreateBooksExtractor).WillOnce(testing::Return(m_BooksExtractor));
		EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));
		EXPECT_CALL(*m_FillTemplateConverter, Fill);
	}
};

TEST_F(BookInteractorTestBase, Create)
{
	SUCCEED();
}

template <typename T>
struct BookInteractorTest : BookInteractorTestBase
{
	static constexpr auto kMode = T::value;

	void TestImpl(InteractorInvoker invoker)
	{
		const std::unordered_map<InteractMode, NavigationMode> interactToNavigationModes {
#define NAVIGATION_MODE_ITEM(NAME) {InteractMode::FindWith##NAME, NavigationMode::NAME},
			NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
		};

		const auto it = interactToNavigationModes.find(kMode);
		ASSERT_NE(it, interactToNavigationModes.end());

		if (!IsOneOf(it->second, NavigationMode::Search, NavigationMode::Reviews))
		{
			EXPECT_CALL(*m_DatabaseProvider, GetDatabase).WillOnce(testing::Return(database));

			if (!IsOneOf(it->second, NavigationMode::Groups, NavigationMode::Favorites))
			{
				EXPECT_CALL(*m_LogicFactory, FindBook(it->second, testing::_, collectionContent.bookId));
			}
		}

		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));
	}
};

template <>
struct BookInteractorTest<ModeTag<InteractMode::Last>> : BookInteractorTestBase
{
	static constexpr auto kMode = InteractMode::Last;

	void TestImpl(InteractorInvoker)
	{
	}
};

template <>
struct BookInteractorTest<ModeTag<InteractMode::Read>> : BookInteractorTestBase
{
	static constexpr auto kMode = InteractMode::Read;

	void TestImpl(const InteractorInvoker invoker)
	{
		EXPECT_CALL(*m_ReaderController, Read(collectionContent.bookId));
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));
	}
};

template <>
struct BookInteractorTest<ModeTag<InteractMode::ExtractAsIs>> : BookInteractorTestBase
{
	static constexpr auto kMode = InteractMode::ExtractAsIs;

	void TestImpl(const InteractorInvoker invoker)
	{
		PrepareExtractTest();
		EXPECT_CALL(*m_BooksExtractor, ExtractAsIs).WillOnce([](QString, const QString&, Util::ExtractedBooks&&, auto callback) {
			callback(true);
		});
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));
	}
};

template <>
struct BookInteractorTest<ModeTag<InteractMode::ExtractAsZip>> : BookInteractorTestBase
{
	static constexpr auto kMode = InteractMode::ExtractAsZip;

	void TestImpl(const InteractorInvoker invoker)
	{
		PrepareExtractTest();
		EXPECT_CALL(*m_BooksExtractor, ExtractAsArchives).WillOnce([](QString, const QString&, Util::ExtractedBooks&&, auto callback) {
			callback(true);
		});
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));
	}
};

template <>
struct BookInteractorTest<ModeTag<InteractMode::Script>> : BookInteractorTestBase
{
	static constexpr auto kMode = InteractMode::Script;

	void TestImpl(const InteractorInvoker invoker)
	{
		IScriptController::Scripts scripts;
		EXPECT_CALL(*m_ScriptControllerProvider, GetScriptController).Times(2).WillRepeatedly(testing::Return(m_ScriptController));
		EXPECT_CALL(*m_ScriptController, GetScripts).Times(2).WillRepeatedly(testing::ReturnRef(scripts));
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));

		scripts.emplace_back(IScriptController::Script { .name = QString { "TestScriptName" } });

		PrepareExtractTest(true);
		EXPECT_CALL(*m_BooksExtractor, ExtractAsScript).WillOnce([](QString, const QString&, Util::ExtractedBooks&&, auto callback) {
			callback(true);
		});
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));
	}
};

template <>
struct BookInteractorTest<ModeTag<InteractMode::NavigationLink>> : BookInteractorTestBase
{
	static constexpr auto kMode = InteractMode::NavigationLink;

	void TestImpl(const InteractorInvoker invoker)
	{
		EXPECT_CALL(*m_ReaderController, Read(collectionContent.bookId));
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString {}));

		EXPECT_CALL(*m_ReaderController, Read(collectionContent.bookId));
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString { "-1" }));

		EXPECT_CALL(*m_ReaderController, Read(collectionContent.bookId));
		EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString { "-1|FakeNavigationTitle" }));

		const auto navigationLinkImpl = [this, invoker](const int column, const QString& navigationTitle, const bool callRead = false) {
			EXPECT_CALL(*m_DatabaseProvider, Execute).WillOnce([this](auto&& task, int) {
				auto result = task.task(*database);
				result(0);
				return 0;
			});
			if (callRead)
			{
				EXPECT_CALL(*m_ReaderController, Read(collectionContent.bookId));
			}
			EXPECT_NO_THROW(std::invoke(invoker, *bookInteractor, collectionContent.bookId, QString("%1|%2").arg(column).arg(navigationTitle)));
		};
#ifdef NDEBUG
		EXPECT_NO_THROW(navigationLinkImpl(BookItem::Column::Author, "FakeNavigationTitle", true));
#else
		EXPECT_DEBUG_DEATH(navigationLinkImpl(BookItem::Column::Author, "FakeNavigationTitle", true), "");
#endif

		EXPECT_CALL(*m_LogicFactory, FindBook(NavigationMode::Series, QString::number(collectionContent.seriesId), collectionContent.bookId));
		EXPECT_NO_THROW(navigationLinkImpl(BookItem::Column::Series, collectionContent.seriesTitle));

		EXPECT_CALL(*m_LogicFactory, FindBook(NavigationMode::Authors, QString::number(collectionContent.authorId), collectionContent.bookId));
		EXPECT_NO_THROW(navigationLinkImpl(BookItem::Column::Author, collectionContent.authorTitle));

		const auto tr = databaseWritable->CreateTransaction();

		const std::tuple<long long, QString, QString, QString, int> toInsert[] {
			{ 100500, "Pupkin",  "Tolyan",           "", 100 },
			{ 100501,       "", "Pushkin",  "Alexander", 101 },
			{ 100502,       "",        "", "Sergiusson", 102 },
			{ 100503,       "",        "",           "", 103 },
		};

		const auto authorCommand = tr->CreateCommand("insert into Authors(AuthorID, LastName, FirstName, MiddleName) values (?, ?, ?, ?)");
		const auto linkCommand   = tr->CreateCommand("insert into Author_List(AuthorID, BookID, OrdNum) values (?, ?, ?)");
		for (const auto& [id, last, first, middle, _] : toInsert)
			authorCommand->Execute(id, last, first, middle);
		for (const auto& [id, _2, _3, _4, ordNum] : toInsert)
			linkCommand->Execute(id, collectionContent.bookId, ordNum);

		tr->CreateCommand("insert into Genre_List(GenreCode, BookID, OrdNum) values ('007.001', ?, 42)")->Execute(collectionContent.bookId);
		tr->Commit();

		EXPECT_CALL(*m_UiFactory, ExecMenu).WillOnce([this](const QStringList& values, const std::function<void(int)>& callback) {
			EXPECT_TRUE(values.contains(collectionContent.authorTitle));
			EXPECT_TRUE(values.contains("Pushkin Alexander"));
			EXPECT_CALL(*m_LogicFactory, FindBook(NavigationMode::Authors, QString { "100501" }, collectionContent.bookId));
			callback(1);
		});
		EXPECT_NO_THROW(navigationLinkImpl(BookItem::Column::Author, collectionContent.authorTitle + ", Pushkin A."));

		EXPECT_CALL(*m_LogicFactory, FindBook(NavigationMode::Genres, collectionContent.genreCode, collectionContent.bookId));
		EXPECT_NO_THROW(navigationLinkImpl(BookItem::Column::Genre, collectionContent.genreTitle));
	}
};

#undef BOOK_INTERACTOR_TEST_MOCK_ITEMS_X_MACRO

using MyModes = testing::Types<
#define INTERACT_ITEM(NAME) ModeTag<InteractMode::NAME>,
	INTERACT_ITEMS_X_MACRO
#undef INTERACT_ITEM
#define NAVIGATION_MODE_ITEM(NAME) ModeTag<InteractMode::FindWith##NAME>,
		NAVIGATION_MODE_ITEMS_X_MACRO
#undef NAVIGATION_MODE_ITEM
			ModeTag<InteractMode::Last>>;

TYPED_TEST_SUITE(BookInteractorTest, MyModes, ModeNameGenerator);

template <InteractMode>
QString FixModeName(QString str)
{
	return str;
}

template <>
QString FixModeName<InteractMode::Script>(const QString str)
{
	return str + ".TestScriptName";
}

TYPED_TEST(BookInteractorTest, OnLinkActivated)
{
	EXPECT_CALL(*this->m_Settings, Get(QString { "Preferences/Interaction/Book/OnLink" }, testing::Matcher<const QVariant&>(testing::_)))
		.WillRepeatedly(testing::Return(FixModeName<TestFixture::kMode>(QString::fromStdString(ModeNameGenerator::GetName<ModeTag<TestFixture::kMode>>(0)))));
	BookInteractorTest<ModeTag<TestFixture::kMode>>::TestImpl(&IBookInteractor::OnLinkActivated);
}

TYPED_TEST(BookInteractorTest, OnDoubleClicked)
{
	EXPECT_CALL(*this->m_Settings, Get(QString { "Preferences/Interaction/Book/OnDoubleClick" }, testing::Matcher<const QVariant&>(testing::_)))
		.WillRepeatedly(testing::Return(FixModeName<TestFixture::kMode>(QString::fromStdString(ModeNameGenerator::GetName<ModeTag<TestFixture::kMode>>(0)))));
	BookInteractorTest<ModeTag<TestFixture::kMode>>::TestImpl(&IBookInteractor::OnDoubleClicked);
}

TYPED_TEST(BookInteractorTest, OnRecentBookMenuTriggered)
{
	EXPECT_CALL(*this->m_Settings, Get(QString { "Preferences/Interaction/Book/OnRecentSelect" }, testing::Matcher<const QVariant&>(testing::_)))
		.WillRepeatedly(testing::Return(FixModeName<TestFixture::kMode>(QString::fromStdString(ModeNameGenerator::GetName<ModeTag<TestFixture::kMode>>(0)))));
	BookInteractorTest<ModeTag<TestFixture::kMode>>::TestImpl(&IBookInteractor::OnRecentBookMenuTriggered);
}

} // namespace
