#include <QComboBox>
#include <QMenuBar>
#include <QTimer>
#include <QWidget>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "fnd/EnumBitmask.h"

#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IMenuCustomizer.h"

#include "gutil/mock/MockParentWidgetProvider.h"
#include "logic/data/DataItem.h"
#include "logic/di_logic.h"
#include "mock/logic/MockFileSystemController.h"
#include "mock/logic/MockMenuCustomizer.h"
#include "mock/ui/MockUiFactory.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/di.h"

namespace {

enum class ObserverToolBarParameter : uint8_t
{
	None          = 0,
	ToolBarFirst  = 1 << 0,
	RootHasAction = 1 << 1,
	ItemHasAction = 1 << 2,
	Last          = 1 << 3
};

}

ENABLE_BITMASK_OPERATORS(ObserverToolBarParameter);

namespace {

using namespace HomeCompa::Flibrary::Test;
using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct MenuCustomizerTest : testing::Test
{
#define MENU_CUSTOMIZER_TEST_MOCK_ITEMS_X_MACRO(X) \
	X(FileSystemController)                        \
	X(UiFactory)                                   \
	X(Settings)                                    \
	X(ParentWidgetProvider)

#define MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	MENU_CUSTOMIZER_TEST_MOCK_ITEMS_X_MACRO(MOCK_ITEM)
#undef MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
#define REGISTER_MOCK_INSTANCE(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		MENU_CUSTOMIZER_TEST_MOCK_ITEMS_X_MACRO(REGISTER_MOCK_INSTANCE)
#undef REGISTER_MOCK_INSTANCE
	} };

#undef MENU_CUSTOMIZER_TEST_MOCK_ITEMS_X_MACRO

	const QVariant yes { true };
	const QVariant no { false };
	const QVariant empty;

	std::shared_ptr<IMenuCustomizer>  menuCustomizer;
	std::shared_ptr<IDataItemFactory> dataItemFactory;

	void SetUp() override
	{
		menuCustomizer = di.Resolve<IMenuCustomizer>();
		ASSERT_TRUE(!!menuCustomizer);

		dataItemFactory = di.Resolve<IDataItemFactory>();
		ASSERT_TRUE(!!dataItemFactory);
	}

	auto SetAddExpects(const IUiFactory::MenuCustomizeFunctor& functor, QObject* obj) const
	{
		auto settingsItem = dataItemFactory->CreateSettingsItem();
		settingsItem->SetData("Key", SettingsItem::Column::Key);
		settingsItem->SetData("Value", SettingsItem::Column::Value);
		settingsItem->SetData("Title", SettingsItem::Column::Title);
		auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
		EXPECT_CALL(*item, GetItem).WillOnce(testing::Return(settingsItem));
		EXPECT_CALL(*item, Setup);
		EXPECT_CALL(*item, GetAbilities).WillOnce(testing::Return(IMenuCustomizer::ItemAbility::Hide));
		EXPECT_CALL(*item, GetHotkey).WillOnce(testing::Return(QString { "HotKey" }));
		EXPECT_CALL(*item, GetIcon).WillOnce(testing::Return(QVariant { QIcon {} }));
		EXPECT_CALL(*item, Hidden).WillOnce(testing::ReturnRef(yes));
		EXPECT_CALL(*item, IsAddedToToolbar).WillOnce(testing::ReturnRef(yes));
		auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*m_Settings, CreateGroupSettings).WillOnce(testing::Return(std::move(subGroup)));
		functor(std::move(item), obj);
		return settingsItem;
	}

	void CheckAdded() const
	{
		const auto root = menuCustomizer->GetRootDataItem();
		ASSERT_TRUE(!!root);
		EXPECT_EQ(root->GetChildCount(), 1);

		EXPECT_EQ(menuCustomizer->GetAbilities("FakeKey"), IMenuCustomizer::ItemAbility::All);
		EXPECT_EQ(menuCustomizer->GetAbilities("Key"), IMenuCustomizer::ItemAbility::Hide);

		EXPECT_TRUE(menuCustomizer->GetHotkey("FakeKey").isEmpty());
		EXPECT_EQ(menuCustomizer->GetHotkey("Key"), "HotKey");

		EXPECT_TRUE(menuCustomizer->GetIcon("FakeKey").isNull());
		EXPECT_TRUE(menuCustomizer->GetIcon("Key").isValid());

		EXPECT_FALSE(menuCustomizer->IsHidden("FakeKey").toBool());
		EXPECT_TRUE(menuCustomizer->IsHidden("Key").toBool());

		EXPECT_FALSE(menuCustomizer->AddedToToolbar("FakeKey").toBool());
		EXPECT_TRUE(menuCustomizer->AddedToToolbar("Key").toBool());
	}

	template <typename T>
	[[nodiscard]] auto GetAddFunctor() const
	{
		return [this](const QString&, T& w, const QString&, const IUiFactory::MenuCustomizeFunctor& functor) {
			auto settingsItem = SetAddExpects(functor, &w);
			return std::make_pair(std::move(settingsItem), &w);
		};
	}

	template <typename>
	void TestAdd(const auto& process)
	{
		auto& widget = process();
		ASSERT_NO_THROW(menuCustomizer->Add("rootKey", widget, "title"));
		CheckAdded();
	}

	void TestObserver(const bool withToolBar = false, const ObserverToolBarParameter parameter = ObserverToolBarParameter::None) const
	{
		QWidget widget;
		QAction action;

		testing::StrictMock<MockMenuCustomizerObserver> observer;
		EXPECT_CALL(observer, GetParentWidget).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(&widget));
		EXPECT_CALL(observer, GetRootKey).Times(testing::AnyNumber()).WillRepeatedly(testing::Return("ObserverRootKey"));
		EXPECT_CALL(observer, RequestMenuItems).Times(2).WillRepeatedly([this](auto functor) {
			QTimer::singleShot(0, [this, functor = std::move(functor)] {
				auto rootMenuItem = dataItemFactory->CreateMenuItem();
				rootMenuItem->SetData("-1", MenuItem::Column::Id);
				rootMenuItem->SetData("RootMenuKey", MenuItem::Column::Key);
				rootMenuItem->SetData("RootMenuTitle", MenuItem::Column::Title);
				auto& menuItem = rootMenuItem->AppendChild(dataItemFactory->CreateMenuItem());
				menuItem->SetData("42", MenuItem::Column::Id);
				menuItem->SetData("MenuKey", MenuItem::Column::Key);
				menuItem->SetData("MenuTitle", MenuItem::Column::Title);
				rootMenuItem->AppendChild(dataItemFactory->CreateMenuItem())->SetData("0", MenuItem::Column::Id);
				auto& subMenu = rootMenuItem->AppendChild(dataItemFactory->CreateMenuItem());
				subMenu->SetData("-1", MenuItem::Column::Id);
				subMenu->SetData("SubMenuKey", MenuItem::Column::Key);
				subMenu->SetData("SubMenuTitle", MenuItem::Column::Title);
				functor("", rootMenuItem);
			});
		});

		EXPECT_CALL(*m_Settings, CreateGroupSettings)
			.WillOnce([](QString) {
				auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
				EXPECT_CALL(*subGroup, GetGroups).WillOnce(testing::Return(QStringList {}));
				return subGroup;
			})
			.WillOnce([](QString) {
				return std::make_unique<testing::StrictMock<MockSettings>>();
			})
			.WillOnce([](QString) {
				return std::make_unique<testing::StrictMock<MockSettings>>();
			});

		EXPECT_CALL(*m_UiFactory, CreateMenuCustomizerItem(testing::_, testing::_))
			.WillOnce([&](IDataItem::Ptr, IMenuCustomizer::IObserver&) {
				auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
				EXPECT_CALL(*item, SetAbilities);
				EXPECT_CALL(*item, Setup);
				if (withToolBar)
				{
					auto* a = !!(parameter & ObserverToolBarParameter::RootHasAction) ? &action : nullptr;
					EXPECT_CALL(*item, GetToolbarAction).WillOnce(testing::Return(a));
				}
				return item;
			})
			.WillOnce([&](IDataItem::Ptr menuItem, IMenuCustomizer::IObserver&) {
				auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
				EXPECT_CALL(*item, SetAbilities);
				EXPECT_CALL(*item, Setup);
				EXPECT_CALL(*item, GetItem).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(std::move(menuItem)));
				if (withToolBar)
				{
					auto* a = !!(parameter & ObserverToolBarParameter::ItemHasAction) ? &action : nullptr;
					EXPECT_CALL(*item, GetToolbarAction).WillOnce(testing::Return(a));
				}
				return item;
			})
			.WillOnce([&](IDataItem::Ptr menuItem, IMenuCustomizer::IObserver&) {
				auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
				EXPECT_CALL(*item, SetAbilities).Times(2);
				EXPECT_CALL(*item, GetAbilities);
				EXPECT_CALL(*item, Setup);
				EXPECT_CALL(*item, GetItem).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(std::move(menuItem)));
				if (withToolBar)
				{
					EXPECT_CALL(*item, GetToolbarAction);
				}
				return item;
			});

		std::unique_ptr<testing::StrictMock<MockMenuCustomizerToolbarController>> toolBarController;
		if (withToolBar)
		{
			toolBarController = std::make_unique<testing::StrictMock<MockMenuCustomizerToolbarController>>();
			EXPECT_CALL(*toolBarController, AddAction).Times(testing::AnyNumber());
		}

		if (toolBarController && !!(parameter & ObserverToolBarParameter::ToolBarFirst))
			menuCustomizer->SetToolbarController(toolBarController.get());

		menuCustomizer->RegisterObserver(&observer);
		menuCustomizer->UpdateItems();

		if (toolBarController && !(parameter & ObserverToolBarParameter::ToolBarFirst))
			menuCustomizer->SetToolbarController(toolBarController.get());

		menuCustomizer->UpdateItems();
		menuCustomizer->UnregisterObserver(&observer);
	}

	void TestSetter(const std::function<void(MockMenuCustomizerItem& item)>& test) const
	{
		QWidget widget;

		auto settingsItem = dataItemFactory->CreateSettingsItem();
		settingsItem->SetData("Key", SettingsItem::Column::Key);
		settingsItem->SetData("Value", SettingsItem::Column::Value);
		settingsItem->SetData("Title", SettingsItem::Column::Title);
		auto  item    = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
		auto& itemRef = *item;
		EXPECT_CALL(itemRef, GetItem).WillOnce(testing::Return(settingsItem));
		EXPECT_CALL(itemRef, Setup);

		auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*m_Settings, CreateGroupSettings).WillOnce(testing::Return(std::move(subGroup)));

		auto f = [item = std::move(item), settingsItem = std::move(settingsItem)](const QString&, QWidget& w, const QString&, const IUiFactory::MenuCustomizeFunctor& functor) mutable {
			functor(std::move(item), &w);
			return std::make_pair(std::move(settingsItem), &w);
		};

		EXPECT_CALL(*m_UiFactory, AddWidgetToMenuCustomizer).WillOnce(std::move(f));
		menuCustomizer->Add("rootKey", widget, "title");

		test(itemRef);
	}

	void HotKeyCollision(const bool showWidget)
	{
		QWidget widget;

		testing::StrictMock<MockMenuCustomizerObserver> observer;
		EXPECT_CALL(observer, GetParentWidget).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(&widget));
		EXPECT_CALL(observer, GetRootKey).Times(testing::AnyNumber()).WillRepeatedly(testing::Return("ObserverRootKey"));

		EXPECT_CALL(*m_Settings, CreateGroupSettings).WillOnce([](QString) {
			auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subGroup, GetGroups).WillOnce(testing::Return(QStringList { "item_42", "item_43", "item_100500" }));

			EXPECT_CALL(*subGroup, CreateGroupSettings).Times(3).WillRepeatedly([](const QString&) {
				auto subSubGroup = std::make_unique<testing::StrictMock<MockSettings>>();
				EXPECT_CALL(*subSubGroup, GetGroups).WillOnce(testing::Return(QStringList {}));
				return subSubGroup;
			});

			return subGroup;
		});

		size_t index = 0;
		EXPECT_CALL(*m_UiFactory, CreateMenuCustomizerItem(testing::_, testing::_))
			.Times(4)
			.WillOnce([&](IDataItem::Ptr, IMenuCustomizer::IObserver&) {
				auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
				EXPECT_CALL(*item, SetAbilities);
				EXPECT_CALL(*item, Setup);
				return item;
			})
			.WillRepeatedly([&](const IDataItem::Ptr& settingsItem, IMenuCustomizer::IObserver&) {
				auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
				if (showWidget && index == 0)
				{
					EXPECT_CALL(*item, SetHotkey);
				}
				if (index == 1)
				{
					settingsItem->SetData("Ctrl+A", SettingsItem::Column::Value);
				}
				++index;
				EXPECT_CALL(*item, SetAbilities);
				EXPECT_CALL(*item, Setup);
				EXPECT_CALL(*item, GetItem).Times(2).WillRepeatedly(testing::Return(settingsItem));
				return item;
			})
			.RetiresOnSaturation();

		EXPECT_CALL(observer, RequestMenuItems).WillOnce([&](auto functor) {
			QTimer::singleShot(0, [&, functor = std::move(functor)] {
				auto rootMenuItem = dataItemFactory->CreateMenuItem();
				rootMenuItem->SetData("-1", MenuItem::Column::Id);
				rootMenuItem->SetData("ObserverRootKey", MenuItem::Column::Key);
				rootMenuItem->SetData("ObserverRootTitle", MenuItem::Column::Title);

				const auto addMenuItem = [&](const QString& id) {
					const auto& item = rootMenuItem->AppendChild(dataItemFactory->CreateMenuItem());
					item->SetData(id, MenuItem::Column::Id);
					item->SetData(QString("item_%1").arg(id), MenuItem::Column::Key);
					item->SetData(QString("itemTitle_%1").arg(id), MenuItem::Column::Title);
				};
				addMenuItem("42");
				addMenuItem("43");
				addMenuItem("100500");

				functor("", rootMenuItem);
			});
		});

		EXPECT_NO_THROW(menuCustomizer->RegisterObserver(&observer));
		EXPECT_NO_THROW(menuCustomizer->UpdateItems());

		if (showWidget)
		{
			widget.show();
			widget.hide();
			EXPECT_TRUE(menuCustomizer->SetHotkey("ObserverRootKey/item_42", "Ctrl+A").isEmpty());
		}
		else
		{
			EXPECT_STREQ(menuCustomizer->SetHotkey("ObserverRootKey/item_42", "Ctrl+A").toStdString().data(), "ObserverRootKey / itemTitle_43");
		}
	}
};

TEST_F(MenuCustomizerTest, IsHiddenByDefault)
{
	EXPECT_FALSE(IMenuCustomizer::IsHiddenByDefault("StubFakeRandomKey"));
	EXPECT_FALSE(IMenuCustomizer::IsHiddenByDefault("MainWindow/menuBar/menuNavigation/Authors_isActive"));
	EXPECT_TRUE(IMenuCustomizer::IsHiddenByDefault("MainWindow/menuBar/menuNavigation/AllBooks_isActive"));
	EXPECT_TRUE(IMenuCustomizer::IsHiddenByDefault("MainWindow/menuBar/menuNavigation/AlreadyRead_isActive"));
	EXPECT_TRUE(IMenuCustomizer::IsHiddenByDefault("Book context menu/Hash"));
	EXPECT_TRUE(IMenuCustomizer::IsHiddenByDefault("MainWindow/menuBar/menuSettings/actionAllSettings"));
}

TEST_F(MenuCustomizerTest, IsHidden)
{
	EXPECT_CALL(*m_UiFactory, CreateMenuCustomizerItem(testing::Matcher<QString>(testing::_))).WillOnce([this](QString) {
		auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
		EXPECT_CALL(*item, Hidden).WillOnce(testing::ReturnRef(yes));
		return item;
	});
	EXPECT_TRUE(menuCustomizer->IsHidden("Key").toBool());

	EXPECT_CALL(*m_UiFactory, CreateMenuCustomizerItem(testing::Matcher<QString>(testing::_))).Times(2).WillRepeatedly([this](QString) {
		auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
		EXPECT_CALL(*item, Hidden).WillOnce(testing::ReturnRef(empty));
		return item;
	});
	EXPECT_FALSE(menuCustomizer->IsHidden("Key").toBool());
	EXPECT_TRUE(menuCustomizer->IsHidden("Book context menu/Hash").toBool());
}

TEST_F(MenuCustomizerTest, GetRootDataItem)
{
	const auto root = menuCustomizer->GetRootDataItem();
	EXPECT_TRUE(!!root);
}

TEST_F(MenuCustomizerTest, AddWidget)
{
	QWidget widget;
	TestAdd<QWidget>([&]() -> QWidget& {
		EXPECT_CALL(*m_UiFactory, AddWidgetToMenuCustomizer).WillOnce(GetAddFunctor<QWidget>());
		return widget;
	});
}

TEST_F(MenuCustomizerTest, AddMenuBar)
{
	QMenuBar widget;
	TestAdd<QMenuBar>([&]() -> QMenuBar& {
		EXPECT_CALL(*m_UiFactory, AddMenuBarToMenuCustomizer).WillOnce(GetAddFunctor<QMenuBar>());
		return widget;
	});
}

TEST_F(MenuCustomizerTest, AddComboBox)
{
	QComboBox widget;
	TestAdd<QComboBox>([&]() -> QComboBox& {
		EXPECT_CALL(*m_UiFactory, AddComboBoxToMenuCustomizer).WillOnce(GetAddFunctor<QComboBox>());
		return widget;
	});
}

TEST_F(MenuCustomizerTest, UpdateItemsEmpty)
{
	EXPECT_NO_THROW(menuCustomizer->UpdateItems());
}

TEST_F(MenuCustomizerTest, ObserverSerialized)
{
	QWidget widget;

	testing::StrictMock<MockMenuCustomizerObserver> observer;
	EXPECT_CALL(observer, GetParentWidget).Times(testing::AnyNumber()).WillRepeatedly(testing::Return(&widget));
	EXPECT_CALL(observer, GetRootKey).Times(testing::AnyNumber()).WillRepeatedly(testing::Return("ObserverRootKey"));

	EXPECT_CALL(*m_Settings, CreateGroupSettings).WillOnce([](QString) {
		auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*subGroup, GetGroups).WillOnce(testing::Return(QStringList { "item1" }));

		EXPECT_CALL(*subGroup, CreateGroupSettings).WillOnce([](QString) {
			auto subSubGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subSubGroup, GetGroups).WillOnce(testing::Return(QStringList {}));
			return subSubGroup;
		});

		return subGroup;
	});
	EXPECT_CALL(*m_UiFactory, CreateMenuCustomizerItem(testing::_, testing::_))
		.WillOnce([&](IDataItem::Ptr, IMenuCustomizer::IObserver&) {
			auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
			EXPECT_CALL(*item, SetAbilities);
			EXPECT_CALL(*item, Setup);
			return item;
		})
		.WillOnce([&](IDataItem::Ptr, IMenuCustomizer::IObserver&) {
			auto item = std::make_unique<testing::StrictMock<MockMenuCustomizerItem>>();
			EXPECT_CALL(*item, SetAbilities);
			EXPECT_CALL(*item, Setup);
			return item;
		});
	EXPECT_CALL(observer, RequestMenuItems).WillOnce([this](auto functor) {
		QTimer::singleShot(0, [this, functor = std::move(functor)] {
			auto rootMenuItem = dataItemFactory->CreateMenuItem();
			rootMenuItem->SetData("-1", MenuItem::Column::Id);
			rootMenuItem->SetData("RootMenuKey", MenuItem::Column::Key);
			rootMenuItem->SetData("RootMenuTitle", MenuItem::Column::Title);
			functor("", rootMenuItem);
		});
	});
	menuCustomizer->RegisterObserver(&observer);
	menuCustomizer->UpdateItems();
	menuCustomizer->UnregisterObserver(&observer);
}

TEST_F(MenuCustomizerTest, Observer)
{
	TestObserver();
}

TEST_F(MenuCustomizerTest, HotKeyCollision)
{
	HotKeyCollision(false);
}

TEST_F(MenuCustomizerTest, HotKeyCollisionDisabled)
{
	HotKeyCollision(true);
}

TEST_F(MenuCustomizerTest, HotKey)
{
	EXPECT_NO_THROW(std::ignore = menuCustomizer->SetHotkey("Key"));

	const auto test = [this](auto& item) {
		EXPECT_CALL(item, SetHotkey(testing::_, QString { "Alt+Ctrl+Del" }));
		EXPECT_CALL(item, SetHotkey(testing::_, QString {}));

		const auto collisions = menuCustomizer->SetHotkey("Key", "Alt+Ctrl+Del");
		EXPECT_TRUE(collisions.isEmpty());

		EXPECT_NO_THROW(std::ignore = menuCustomizer->SetHotkey("Key"));
	};

	TestSetter(test);
}

TEST_F(MenuCustomizerTest, Hide)
{
	EXPECT_NO_THROW(menuCustomizer->Hide("Key", true));

	const auto test = [this](auto& item) {
		EXPECT_CALL(item, Hide(testing::_, true));
		EXPECT_CALL(item, Hide(testing::_, false));

		EXPECT_NO_THROW(menuCustomizer->Hide("Key", true));
		EXPECT_NO_THROW(menuCustomizer->Hide("Key", false));
	};

	TestSetter(test);
}

TEST_F(MenuCustomizerTest, AddToToolbar)
{
	EXPECT_NO_THROW(menuCustomizer->AddToToolbar("Key", true));

	const auto test = [this](auto& item) {
		EXPECT_CALL(item, AddToToolbar(testing::_, true)).Times(2);
		EXPECT_CALL(item, AddToToolbar(testing::_, false)).Times(2);

		EXPECT_NO_THROW(menuCustomizer->AddToToolbar("Key", true));
		EXPECT_NO_THROW(menuCustomizer->AddToToolbar("Key", false));

		MockMenuCustomizerToolbarController toolBarController;
		EXPECT_CALL(item, GetToolbarAction);
		menuCustomizer->SetToolbarController(&toolBarController);

		EXPECT_CALL(item, GetToolbarAction);
		EXPECT_CALL(toolBarController, AddAction);
		EXPECT_NO_THROW(menuCustomizer->AddToToolbar("Key", true));

		EXPECT_CALL(toolBarController, RemoveAction);
		EXPECT_NO_THROW(menuCustomizer->AddToToolbar("Key", false));
	};

	TestSetter(test);
}

TEST_F(MenuCustomizerTest, SetIcon)
{
	EXPECT_TRUE(menuCustomizer->SetIcon("Key", "fake/path").has_value());

	const auto test = [this](auto& item) {
		EXPECT_CALL(item, SetIcon).WillOnce([](ISettings&, const QVariant&, const QByteArray& bytes) {
			EXPECT_TRUE(bytes.isEmpty());
		});
		EXPECT_TRUE(menuCustomizer->SetIcon("Key").has_value());

		EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray {}));
		EXPECT_FALSE(menuCustomizer->SetIcon("Key", "fake/path").has_value());

		EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "badIconBody" }));
		EXPECT_CALL(*m_UiFactory, CreateIcon).WillOnce(testing::Return(std::shared_ptr<QIcon> {}));
		EXPECT_FALSE(menuCustomizer->SetIcon("Key", "fake/path").has_value());

		EXPECT_CALL(*m_FileSystemController, Read).WillOnce(testing::Return(QByteArray { "goodIconBody" }));
		EXPECT_CALL(*m_UiFactory, CreateIcon).WillOnce(testing::Return(std::make_shared<QIcon>()));
		EXPECT_CALL(item, SetIcon).WillOnce([](ISettings&, const QVariant&, const QByteArray& bytes) {
			EXPECT_FALSE(bytes.isEmpty());
		});
		EXPECT_TRUE(menuCustomizer->SetIcon("Key", "fake/path").has_value());
	};

	TestSetter(test);
}

struct ObserverToolbar
    : MenuCustomizerTest
    , testing::WithParamInterface<int>
{
};

INSTANTIATE_TEST_SUITE_P(MenuCustomizerTest, ObserverToolbar, testing::Range(0, static_cast<int>(ObserverToolBarParameter::Last)));

TEST_P(ObserverToolbar, Test)
{
	const auto param = static_cast<ObserverToolBarParameter>(GetParam());
	TestObserver(true, param);
}

} // namespace
