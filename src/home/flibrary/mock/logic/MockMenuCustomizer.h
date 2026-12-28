#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IMenuCustomizer.h"

namespace HomeCompa::Flibrary::Test {

class MockMenuCustomizerItem : public IMenuCustomizer::IItem
{
public: // IMenuCustomizer::IItem
	MOCK_METHOD(IDataItem::Ptr, GetItem, (), (const, noexcept, override));
	MOCK_METHOD(IMenuCustomizer::ItemAbility, GetAbilities, (), (const, noexcept, override));
	MOCK_METHOD(const QVariant&, IsAddedToToolbar, (), (const, noexcept, override));
	MOCK_METHOD(const QVariant&, Hidden, (), (const, noexcept, override));
	MOCK_METHOD(void, SetHotkey, (ISettings & settings, const QString& hotkey), (override));
	MOCK_METHOD(void, SetIcon, (ISettings & settings, const QVariant& value, const QByteArray& bytes), (override));
	MOCK_METHOD(void, Hide, (ISettings & settings, bool value), (override));
	MOCK_METHOD(void, AddToToolbar, (ISettings & settings, bool add), (override));
	MOCK_METHOD(void, SetAbilities, (IMenuCustomizer::ItemAbility abilities), (noexcept, override));
	MOCK_METHOD(void, SetEnabled, (bool), (override));
	MOCK_METHOD(void, Setup, (const ISettings& settings, const IUiFactory& uiFactory), (override));
	MOCK_METHOD(QString, GetHotkey, (), (const, override));
	MOCK_METHOD(QVariant, GetIcon, (), (const, override));
	MOCK_METHOD(QAction*, GetToolbarAction, (), (const, override));
};

class MockMenuCustomizerObserver : public IMenuCustomizer::IObserver
{
public: // IMenuCustomizer::IObserver
	MOCK_METHOD(const char*, GetRootKey, (), (const, noexcept, override));
	MOCK_METHOD(QWidget*, GetParentWidget, (), (noexcept, override));
	MOCK_METHOD(void, RequestMenuItems, (RequestMenuCallback callback), (override));
	MOCK_METHOD(void, OnHotkeyActivated, (const QString& key), (override));
};

class MockMenuCustomizerToolbarController : public IMenuCustomizer::IToolbarController
{
public: // IMenuCustomizer::IToolbarController
	MOCK_METHOD(void, AddAction, (const QString& key, QAction* action), (override));
	MOCK_METHOD(void, RemoveAction, (const QString& key), (override));
};

class MockMenuCustomizer : public IMenuCustomizer
{
	using SetIconResult = std::expected<void, QString>;

public: // IMenuCustomizer
	MOCK_METHOD(IDataItem::Ptr, GetRootDataItem, (), (const, noexcept, override));
	MOCK_METHOD(ItemAbility, GetAbilities, (const QString& key), (const override));
	MOCK_METHOD(QString, GetHotkey, (const QString& key), (const override));
	MOCK_METHOD(QVariant, GetIcon, (const QString& key), (const override));
	MOCK_METHOD(QVariant, IsHidden, (const QString& key), (const override));
	MOCK_METHOD(QVariant, AddedToToolbar, (const QString& key), (const override));
	MOCK_METHOD(void, UpdateItems, (), (override));
	MOCK_METHOD(void, Add, (const QString& rootKey, QWidget& widget, const QString& title), (override));
	MOCK_METHOD(void, Add, (const QString& rootKey, QMenuBar& menuBar, const QString& title), (override));
	MOCK_METHOD(void, Add, (const QString& rootKey, QComboBox& comboBox, const QString& title), (override));
	MOCK_METHOD(QString, SetHotkey, (const QString& key, const QString& shortCut), (override));
	MOCK_METHOD(void, Hide, (const QString& key, bool hidden), (override));
	MOCK_METHOD(void, AddToToolbar, (const QString& key, bool add), (override));
	MOCK_METHOD(SetIconResult, SetIcon, (const QString& key, const QString& path), (override));
	MOCK_METHOD(void, SetToolbarController, (IToolbarController * toolbarController), (noexcept, override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

static_assert(!std::is_abstract_v<MockMenuCustomizerItem>, "MockMenuCustomizerItem is abstract!");
static_assert(!std::is_abstract_v<MockMenuCustomizerObserver>, "MockMenuCustomizerObserver is abstract!");
static_assert(!std::is_abstract_v<MockMenuCustomizerToolbarController>, "MockMenuCustomizerToolbarController is abstract!");
static_assert(!std::is_abstract_v<MockMenuCustomizer>, "MockMenuCustomizer is abstract!");

} // namespace HomeCompa::Flibrary::Test
