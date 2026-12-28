#include "UiFactory.h"

#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIconEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenuBar>
#include <QPainter>
#include <QShortcut>
#include <QStackedWidget>
#include <QSvgRenderer>
#include <QToolTip>

#include "fnd/FindPair.h"
#include "fnd/IsOneOf.h"
#include "fnd/Settings.h"

#include "database/interface/IDatabase.h"
#include "database/interface/ITransaction.h"

#include "interface/constants/ProductConstant.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/localization.h"
#include "interface/logic/ILogicFactory.h"
#include "interface/logic/IMenuCustomizer.h"
#include "interface/logic/IScriptController.h"
#include "interface/logic/ITreeViewController.h"
#include "interface/ui/IClipboard.h"
#include "interface/ui/dialogs/IComboBoxTextDialog.h"

#include "Hypodermic/Hypodermic.h"
#include "delegate/TreeViewDelegate/TreeViewDelegateBooks.h"
#include "delegate/TreeViewDelegate/TreeViewDelegateNavigation.h"
#include "dialogs/AddCollectionDialog.h"
#include "dialogs/ChangeSizeDialog.h"
#include "dialogs/CustomizeMenuDialog.h"
#include "dialogs/FilterSettingsDialog.h"
#include "dialogs/OpdsDialog.h"
#include "dialogs/SettingsDialog.h"
#include "dialogs/script/ScriptDialog.h"
#include "filters/DateIntervalFilterWidget.h"
#include "filters/FastFilterWidget.h"
#include "filters/RangeFilterWidget.h"
#include "logic/data/DataItem.h"
#include "util/ImageUtil.h"
#include "utilgui/CheckableMenu.h"
#include "utilgui/GeometryRestorable.h"
#include "version/AppVersion.h"
#include "widgets/ClickableLabel.h"

#include "AuthorReview.h"
#include "CollectionCleaner.h"
#include "ImageViewer.h"
#include "QtTypes.h"
#include "QueryWindow.h"
#include "TreeView.h"
#include "log.h"

#include "config/git_hash.h"
#include "config/version.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

constexpr auto CONTEXT                       = "Dialog";
constexpr auto ABOUT_TITLE                   = QT_TRANSLATE_NOOP("Dialog", "About FLibrary");
constexpr auto ABOUT_DESCRIPTION             = QT_TRANSLATE_NOOP("Dialog", "Another e-library book cataloger");
constexpr auto ABOUT_VERSION                 = QT_TRANSLATE_NOOP("Dialog", "Version: %1 (%2) %3");
constexpr auto ABOUT_LICENSE                 = QT_TRANSLATE_NOOP("Dialog", "Distributed under license %1");
constexpr auto PERSONAL_BUILD                = QT_TRANSLATE_NOOP("Dialog", "<p>Personal <a href='%1'>%2</a> build</p>");
constexpr auto VERSION_COPIED                = QT_TRANSLATE_NOOP("Dialog", "The program version has been copied to the clipboard");
constexpr auto CLEAR_RECENT_BOOKS            = QT_TRANSLATE_NOOP("Dialog", "Cleanup recent books list");
constexpr auto SELECT_IMAGE_BACKGROUND_COLOR = QT_TRANSLATE_NOOP("Dialog", "Specify the background color of the image");
constexpr auto SELECT_MENU_SETTINGS_FILE     = QT_TRANSLATE_NOOP("Dialog", "Select menu settings file");
constexpr auto MENU_SETTINGS_FILE_FILTER     = QT_TRANSLATE_NOOP("Dialog", "Menu settings files (*.flimnu);;All files (*.*)");
constexpr auto CANNOT_WRITE                  = QT_TRANSLATE_NOOP("Dialog", "Cannot write to '%1'");
constexpr auto CANNOT_READ                   = QT_TRANSLATE_NOOP("Dialog", "Cannot read from '%1'");
constexpr auto MENU_SETTINGS_SAVED_OK        = QT_TRANSLATE_NOOP("Dialog", "The menu settings have been successfully saved");
constexpr auto MENU_SETTINGS_SAVED_FAILED    = QT_TRANSLATE_NOOP("Dialog", "An error occurred while saving the menu settings");

constexpr const char* COMPONENTS[] = {
	"<hr><table style='font-size:50%'>",
	QT_TRANSLATE_NOOP("Dialog", "<tr><td style='text-align: center'>Components / Libraries</td></tr>"),
	// ReSharper disable StringLiteralTypo
	// clang-format off
	"<tr><td><a href='https://wiki.qt.io/Main'>Qt</a> &copy; 2024 The Qt Company Ltd <a href='https://www.gnu.org/licenses/lgpl-3.0.html#license-text'>GNU LGPL v3</a></td></tr>",
	"<tr><td><a href='https://github.com/ybainier/Hypodermic'>Hypodermic</a> &copy; 2016 Hypodermic Project <a href='https://opensource.org/license/mit'>MIT</a></td></tr>",
	"<tr><td><a href='https://github.com/SergiusTheBest/plog'>plog</a> &copy; 2022 <a href='https://github.com/SergiusTheBest'>Sergey Podobry</a> <a href='https://opensource.org/license/mit'>MIT</a></td></tr>",
	"<tr><td><a href='https://xerces.apache.org/xerces-c/'>Xerces-C++ XML Parser</a> &copy; 2024 The Apache Xerces&trade; Project <a href='https://www.apache.org/licenses/LICENSE-2.0.html'>Apache License v2</a></td></tr>",
	"<tr><td><a href='https://www.boost.org/'>boost</a> &copy; boost C++ libraries <a href='https://www.boost.org/LICENSE_1_0.txt'>Boost Software License v1.0</a></td></tr>",
	"<tr><td><a href='https://www.7-zip.org/'>7z</a> &copy; 1999-2023 Igor Pavlov <a href='https://www.7-zip.org/license.txt'>GNU LGPL, BSD 3-clause License</a></td></tr>",
	"<tr><td><a href='https://zlib.net/'>zlib</a> &copy; 1995-2026 zlib software <a href='http://gailly.net/'>Jean-loup Gailly</a> and <a href='http://en.wikipedia.org/wiki/Mark_Adler'>Mark Adler</a> <a href='https://zlib.net/zlib_license.html'>zlib license</a></td></tr>",
	"<tr><td><a href='https://github.com/libjxl/libjxl'>libjxl</a> &copy; the JPEG XL Project Authors <a href='https://opensource.org/license/bsd-3-clause'>BSD 3-clause License</a></td></tr>",
	"<tr><td><a href='https://djvu.sourceforge.net/'>DjVu Libre</a> &copy; <a href='http://www.lizardtech.com/'>LizardTech Inc.</a> <a href='https://www.gnu.org/licenses/old-licenses/gpl-2.0.txt'>GPL-2.0 License</a></td></tr>",
	"<tr><td><a href='https://poppler.freedesktop.org/'>Poppler</a> &copy; <a href='https://www.freedesktop.org/wiki/'>freedesktop.org</a> <a href='https://www.gnu.org/licenses/gpl-3.0.txt'>GPL-3.0 License</a></td></tr>",
	"<tr><td><a href='https://github.com/bfabiszewski/libmobi'>libmobi</a> &copy; <a href='https://github.com/bfabiszewski'>bfabiszewski</a> <a href='https://www.gnu.org/licenses/lgpl-3.0.html#license-text'>GNU LGPL v3</a></td></tr>",
	"<tr><td><a href='https://github.com/rikyoz/bit7z'>bit7z</a> &copy; 2014-2024 <a href='https://github.com/rikyoz'>Riccardo Ostani</a> <a href='https://github.com/rikyoz/bit7z/blob/master/LICENSE'>MPL-2.0</a></td></tr>",
	"<tr><td><a href='https://www.sqlite.org/'>SQLite</a> <a href='https://www.sqlite.org/copyright.html'>Public Domain</a></td></tr>",
	"<tr><td><a href='https://github.com/iwongu/sqlite3pp'>sqlite3pp</a> &copy; 2023 <a href='https://github.com/iwongu'>Wongoo Lee</a> <a href='https://opensource.org/license/mit'>MIT</a></td></tr>",
	"<tr><td><a href='https://github.com/heimdallr/ReactApp'>FLibrary React interface</a> &copy; 2025 alloroc2 <a href='https://opensource.org/license/mit'>MIT</a></td></tr>",
	"<tr><td><a href='https://icu.unicode.org/'>ICU</a> &copy; 2016-2025 Unicode, Inc. <a href='https://www.unicode.org/copyright.html#License'>Open Source License</a></td></tr>",
	"<tr><td><a href='https://cimg.eu/'>CImg</a> &copy; 2004, David Tschumperlé - GREYC UMR CNRS 6072, Image team. <a href='http://www.cecill.info/licences/Licence_CeCILL-C_V1-en.txt'>CeCILL-C</a></td></tr>",
	"<tr><td>GUI icon pack &copy; 2026 <a href='https://gemini.google.com'>Google Gemini</a> <a href='https://creativecommons.org/publicdomain/zero/1.0/'>CC0 1.0</a></td></tr>",
	// clang-format on
	// ReSharper enable StringLiteralTypo
	"</table>"
};
constexpr auto ABOUT_TEXT        = "%1<p>%2<p><a href='%3'>%3</a><p>%4%5";
constexpr auto COPY_VERSION_LINK = "copy://version";
TR_DEF

constexpr auto MAX_MENU_ITEM_COUNT_KEY       = "Preferences/RecentBooksMenu/MaxCount";
constexpr auto MENU_ITEM_TITLE_FORMAT_KEY    = "Preferences/RecentBooksMenu/TitleFormat";
constexpr auto MENU_ITEM_DATETIME_FORMAT_KEY = "Preferences/RecentBooksMenu/DateTimeFormat";

constexpr auto MAX_MENU_ITEM_DEFAULT             = 16;
constexpr auto MENU_ITEM_TITLE_FORMAT_DEFAULT    = "%author% \t %title%";
constexpr auto MENU_ITEM_DATETIME_FORMAT_DEFAULT = "yyyy-MM-dd hh:mm:ss";
constexpr auto MENU_SETTINGS_FILE_DIALOG_KEY     = "MenuSettings";

constexpr auto BASE_ICON_COLOR_TEMPLATE_KEY = "Preferences/MenuCustomization/BaseIconColor%1Theme";
constexpr auto THEME_SEPARATED              = "Preferences/MenuCustomization/ThemeSeparated";

constexpr auto MENU_CUSTOM_ROOT = "ui/MenuCustomization";
constexpr auto HOTKEY           = "hotkey";
constexpr auto HIDDEN           = "hidden";
constexpr auto TOOLBAR          = "toolbar";
constexpr auto ICON             = "icon";
constexpr auto TITLE            = "title";
constexpr auto ID               = "id";
constexpr auto VALUES           = "values";
constexpr auto BASE64_PREFIX    = "base64#";

struct ColorSchemeDescription
{
	const char* name;
	uint32_t    defaultBaseColor;
	const char* iconKey;
};

constexpr ColorSchemeDescription DARK { "Dark", 0xffffff, "iconDark" };
constexpr ColorSchemeDescription LIGHT { "Light", 0x222222, "iconLight" };

bool IsDarkMode()
{
	QPalette palette     = QGuiApplication::palette();
	QColor   windowColor = palette.color(QPalette::Window);
	return windowColor.lightness() < 128;
}

QString GetPersonalBuildString()
{
	// ReSharper disable once CppCompileTimeConstantCanBeReplacedWithBooleanConstant
	if constexpr (*PERSONAL_BUILD_NAME)
		return Loc::Tr(CONTEXT, PERSONAL_BUILD).arg(PERSONAL_BUILD_URI, PERSONAL_BUILD_NAME);
	else
		return QString {};
}

template <typename T>
QWidget* CreateStackedPage(Hypodermic::Container& container, const QObject* signalReceiver)
{
	auto  page       = container.resolve<T>();
	auto* pagePtr    = page.get();
	auto  connection = std::make_shared<QMetaObject::Connection>();
	*connection      = QObject::connect(
		pagePtr,
		qOverload<QStackedWidget*, std::shared_ptr<QWidget>, int>(&StackedPage::StateChanged),
		signalReceiver,
		[page = std::move(page), connection](QStackedWidget*, [[maybe_unused]] const std::shared_ptr<QWidget>& widget, [[maybe_unused]] const int state) mutable {
			assert(widget.get() == page.get() && state == StackedPage::State::Created);
			QObject::disconnect(*connection);
		},
		Qt::QueuedConnection
	);
	return pagePtr;
}

class SvgMemoryIconEngine final : public QIconEngine
{
public:
	explicit SvgMemoryIconEngine(QByteArray svgData)
		: m_svgData(std::move(svgData))
	{
		m_renderer.load(m_svgData);
	}

	SvgMemoryIconEngine(QByteArray svgData, const ISettings& settings)
		: m_svgData(std::move(svgData))
	{
		FixDataForColorScheme(settings);
		m_renderer.load(m_svgData);
	}

private: // QIconEngine
	void paint(QPainter* painter, const QRect& rect, QIcon::Mode, QIcon::State) override
	{
		if (m_renderer.isValid())
			m_renderer.render(painter, rect);
	}

	QIconEngine* clone() const override
	{
		return new SvgMemoryIconEngine(m_svgData);
	}

	QPixmap pixmap(const QSize& size, const QIcon::Mode mode, const QIcon::State state) override
	{
		QPixmap pixmap(size);
		pixmap.fill(Qt::transparent);
		QPainter painter(&pixmap);
		paint(&painter, QRect(QPoint(0, 0), size), mode, state);
		return pixmap;
	}

private:
	void FixDataForColorScheme(const ISettings& settings)
	{
		const auto& colorSchemeDescription = IsDarkMode() ? DARK : LIGHT;
		const auto  schemeBaseColor        = settings.Get(QString(BASE_ICON_COLOR_TEMPLATE_KEY).arg(colorSchemeDescription.name), colorSchemeDescription.defaultBaseColor);
		m_svgData.replace(R"(stroke="#SCHEME_BASE_COLOR")", QString(R"(stroke="#%1")").arg(schemeBaseColor, 6, 16, QChar { '0' }).toUtf8());
		m_svgData.replace(R"(fill="#SCHEME_BASE_COLOR")", QString(R"(fill="#%1")").arg(schemeBaseColor, 6, 16, QChar { '0' }).toUtf8());
	}

private:
	QByteArray   m_svgData;
	QSvgRenderer m_renderer;
};

QString GetName(const QString& parent, const QString& child, const QString& key = {})
{
	return QString("%1%2%3").arg(parent.isEmpty() ? QString {} : QString("%1/").arg(parent), child, key.isEmpty() ? QString {} : QString("/%1").arg(key));
}

QString RemoveAmp(QString str)
{
	return str.remove('&');
}

IDataItem::Ptr AddChildObject(const IDataItemFactory& dataItemFactory, IDataItem& parent, const QObject& obj, QString objTitle)
{
	auto child = dataItemFactory.CreateSettingsItem();
	child->SetData(GetName(parent.GetData(SettingsItem::Column::Key), obj.objectName()), SettingsItem::Column::Key);
	child->SetData(RemoveAmp(std::move(objTitle)), SettingsItem::Column::Title);
	return parent.AppendChild(std::move(child));
}

IDataItem::Ptr AddChild(const IDataItemFactory& dataItemFactory, IDataItem& parent, const QAction& action, QString objTitle)
{
	if (action.objectName().isEmpty())
	{
		if (const auto text = action.text(); !text.isEmpty())
		{
			PLOGW << action.text() << ": objectName is empty";
		}
		return {};
	}

	auto actionItem = AddChildObject(dataItemFactory, parent, action, std::move(objTitle));
	actionItem->SetData(action.shortcut().toString(), SettingsItem::Column::Value);

	return actionItem;
}

const auto setForceGetterStub = [](const QString&) {
	return false;
};

class MenuCustomizerItemBase : public IMenuCustomizer::IItem
{
	static std::unique_ptr<ISettings> s_settingsStub;
	static bool                       s_themeSeparated;

	template <typename SetForceGetter = decltype(setForceGetterStub)>
	void Set(ISettings& settings, const QString& key, const bool value, const SetForceGetter& setForceGetter = setForceGetterStub) const
	{
		const auto id          = m_item->GetData(SettingsItem::Column::Key);
		const auto settingsKey = GetName(MENU_CUSTOM_ROOT, id, key);
		if (value || setForceGetter(id))
			settings.Set(settingsKey, value);
		else
			settings.Remove(settingsKey);
	}

public:
	static void SetThemeSeparated(const bool value) noexcept
	{
		s_themeSeparated = value;
	}

public:
	MenuCustomizerItemBase(IDataItem::Ptr item, const IMenuCustomizer::ItemAbility abilities)
		: m_item { std::move(item) }
		, m_abilities { abilities }
	{
	}

protected: // IMenuCustomizer::IItem
	[[nodiscard]] IDataItem::Ptr GetItem() const noexcept override
	{
		return m_item;
	}

	[[nodiscard]] IMenuCustomizer::ItemAbility GetAbilities() const noexcept override
	{
		return m_abilities;
	}

	[[nodiscard]] const QVariant& IsAddedToToolbar() const noexcept override
	{
		return m_addedToToolbar;
	}

	[[nodiscard]] const QVariant& Hidden() const noexcept override
	{
		return m_hidden;
	}

	void SetAbilities(const IMenuCustomizer::ItemAbility abilities) noexcept override
	{
		m_abilities = abilities;
	}

	void Hide(ISettings& settings, const bool value) override
	{
		m_hidden = value;
		Set(settings, HIDDEN, value, [](const QString& id) {
			return IMenuCustomizer::IsHiddenByDefault(id);
		});
	}

	void AddToToolbar(ISettings& settings, const bool add) override
	{
		m_addedToToolbar = add;
		Set(settings, TOOLBAR, add);
		if (add)
			settings.Set(GetName(MENU_CUSTOM_ROOT, m_item->GetData(SettingsItem::Column::Key), TITLE), m_item->GetData(SettingsItem::Column::Title));
	}

	void SetEnabled(bool) override
	{
	}

	void SetHotkey(ISettings&, const QString&) override
	{
	}

	QAction* GetToolbarAction() const override
	{
		return m_addedToToolbar.isValid() && m_addedToToolbar.toBool() ? m_toolbarAction : nullptr;
	}

	QVariant GetIcon() const override
	{
		return {};
	}

	QString GetHotkey() const override
	{
		return {};
	}

	void SetIcon(ISettings& settings, const QVariant&, const QByteArray& bytes) override
	{
		const auto key = GetName(MENU_CUSTOM_ROOT, m_item->GetData(SettingsItem::Column::Key), !s_themeSeparated ? ICON : IsDarkMode() ? DARK.iconKey : LIGHT.iconKey);
		bytes.isEmpty() ? settings.Set(key, QString {}) : settings.Set(key, bytes);
	}

	void Setup(const ISettings& settings, const IUiFactory& uiFactory) override
	{
		if (m_item->GetData(SettingsItem::Column::Title).isEmpty())
			if (const auto var = settings.Get(TITLE); var.isValid())
				m_item->SetData(var.toString(), SettingsItem::Column::Title);

		if (const auto var = settings.Get(HOTKEY); var.isValid())
			SetHotkey(*s_settingsStub, var.toString());

		if (const auto var = settings.Get(HIDDEN); var.isValid())
			Hide(*s_settingsStub, var.toBool());
		else if (IMenuCustomizer::IsHiddenByDefault(m_item->GetData(SettingsItem::Column::Key)))
			Hide(*s_settingsStub, true);

		if (const auto var = settings.Get(!s_themeSeparated ? ICON : IsDarkMode() ? DARK.iconKey : LIGHT.iconKey); var.isValid())
			SetIcon(*s_settingsStub, QVariant::fromValue(*uiFactory.CreateIcon(var.toByteArray())), {});

		{
			const auto var = settings.Get(TOOLBAR);
			AddToToolbar(*s_settingsStub, var.isValid() && var.toBool());
		}
	}

protected:
	bool AddToToolbarImpl(ISettings& settings, const bool add, std::function<void()> f)
	{
		MenuCustomizerItemBase::AddToToolbar(settings, add);
		if (!add)
			return false;

		auto hotkey = GetHotkey();
		if (!hotkey.isEmpty())
			hotkey.prepend("  ");

		m_toolbarAction = new QAction(GetIcon().value<QIcon>(), m_item->GetData(SettingsItem::Column::Title));
		m_toolbarAction->setToolTip(m_toolbarAction->text() + hotkey);
		QObject::connect(m_toolbarAction, &QAction::triggered, std::move(f));

		return true;
	}

protected:
	IDataItem::Ptr               m_item;
	IMenuCustomizer::ItemAbility m_abilities { IMenuCustomizer::ItemAbility::All };
	QVariant                     m_hidden { false };
	QVariant                     m_addedToToolbar { false };
	QAction*                     m_toolbarAction { nullptr };
};

std::unique_ptr<ISettings> MenuCustomizerItemBase::s_settingsStub { SettingsFactory::CreateStub() };

bool MenuCustomizerItemBase::s_themeSeparated { true };

class MenuCustomizerItemAction final : public MenuCustomizerItemBase
{
public:
	MenuCustomizerItemAction(IDataItem::Ptr item, const IMenuCustomizer::ItemAbility abilities, QAction& action)
		: MenuCustomizerItemBase(std::move(item), abilities)
		, m_action { action }
	{
	}

private: // IMenuCustomizer::IItem
	void Hide(ISettings& settings, const bool value) override
	{
		MenuCustomizerItemBase::Hide(settings, value);
		m_action.setVisible(!value);
	}

	void SetHotkey(ISettings& settings, const QString& hotkey) override
	{
		m_item->SetData(hotkey, SettingsItem::Column::Value);
		const auto keySequence = hotkey.isEmpty() ? QKeySequence {} : QKeySequence(hotkey, QKeySequence::PortableText);
		m_action.setShortcut(keySequence);
		const auto key = GetName(MENU_CUSTOM_ROOT, m_item->GetData(SettingsItem::Column::Key), HOTKEY);
		hotkey.isEmpty() ? settings.Remove(key) : (void)settings.Set(key, m_action.shortcut().toString(QKeySequence::PortableText));
	}

	QVariant GetIcon() const override
	{
		auto icon = m_action.icon();
		return icon.isNull() ? QVariant {} : QVariant::fromValue(std::move(icon));
	}

	QString GetHotkey() const override
	{
		return m_action.shortcut().toString();
	}

	void SetIcon(ISettings& settings, const QVariant& value, const QByteArray& bytes) override
	{
		m_action.setIcon(value.value<QIcon>());
		MenuCustomizerItemBase::SetIcon(settings, value, bytes);
	}

	void AddToToolbar(ISettings& settings, const bool add) override
	{
		if (!AddToToolbarImpl(settings, add, [this] {
				m_action.trigger();
			}))
			return;

		assert(m_toolbarAction);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		m_toolbarAction->setEnabled(m_action.isEnabled());
		QObject::connect(&m_action, &QAction::enabledChanged, m_toolbarAction, &QAction::setEnabled);
#endif
	}

	void SetEnabled(const bool enabled) override
	{
		if (enabled)
		{
			if (m_canEnable)
			{
				m_action.setEnabled(enabled);
				m_canEnable = false;
			}
		}
		else
		{
			if (m_action.isEnabled())
			{
				m_action.setEnabled(enabled);
				m_canEnable = true;
			}
		}
	}

private:
	QAction& m_action;
	bool     m_canEnable { false };
};

class MenuCustomizerItemShortCut
    : public MenuCustomizerItemBase
    , public QObject
{
protected:
	MenuCustomizerItemShortCut(IDataItem::Ptr item, const IMenuCustomizer::ItemAbility abilities, QShortcut* shortcut)
		: MenuCustomizerItemBase(std::move(item), abilities)
		, m_shortcut { shortcut }
	{
	}

protected: // IMenuCustomizer::IItem
	void SetHotkey(ISettings& settings, const QString& hotkey) override
	{
		m_item->SetData(hotkey, SettingsItem::Column::Value);
		const auto keySequence = hotkey.isEmpty() ? QKeySequence {} : QKeySequence(hotkey, QKeySequence::PortableText);
		m_shortcut->setKey(keySequence);
		const auto key = GetName(MENU_CUSTOM_ROOT, m_item->GetData(SettingsItem::Column::Key), HOTKEY);
		hotkey.isEmpty() ? settings.Remove(key) : (void)settings.Set(key, m_shortcut->key().toString(QKeySequence::PortableText));
	}

	QVariant GetIcon() const override
	{
		return m_icon;
	}

	QString GetHotkey() const override
	{
		return m_shortcut->key().toString();
	}

	void SetIcon(ISettings& settings, const QVariant& value, const QByteArray& bytes) override
	{
		m_icon = value;
		MenuCustomizerItemBase::SetIcon(settings, value, bytes);
	}

	void AddToToolbar(ISettings& settings, const bool add) override
	{
		if (!AddToToolbarImpl(settings, add, [this] {
				emit m_shortcut->activated();
			}))
			return;

		assert(m_toolbarAction);
		m_toolbarAction->setEnabled(m_shortcut->isEnabled());
		m_shortcut->installEventFilter(this);
	}

	void SetEnabled(const bool enabled) override
	{
		m_shortcut->setEnabled(enabled);
		if (m_toolbarAction)
			m_toolbarAction->setEnabled(enabled);
	}

private:
	bool eventFilter(QObject* watched, QEvent* event) override
	{
		if (watched == m_shortcut && event->type() == QEvent::EnabledChange)
			m_toolbarAction->setEnabled(m_shortcut->isEnabled());

		return QObject::eventFilter(watched, event);
	}

protected:
	QShortcut* m_shortcut;
	QVariant   m_icon;
};

class MenuCustomizerItemComboBox final : public MenuCustomizerItemShortCut
{
public:
	MenuCustomizerItemComboBox(IDataItem::Ptr item, const IMenuCustomizer::ItemAbility abilities, QComboBox& comboBox, const int index)
		: MenuCustomizerItemShortCut(std::move(item), abilities, new QShortcut(&comboBox))
		, m_comboBox { comboBox }
		, m_index { index }
	{
		connect(m_shortcut, &QShortcut::activated, [this] {
			m_comboBox.setCurrentIndex(m_index);
		});
	}

private: // IMenuCustomizer::IItem
	void SetIcon(ISettings& settings, const QVariant& value, const QByteArray& bytes) override
	{
		MenuCustomizerItemShortCut::SetIcon(settings, value, bytes);
		m_comboBox.setItemData(m_index, m_icon, Qt::DecorationRole);
	}

private:
	QComboBox& m_comboBox;
	const int  m_index;
};

class MenuCustomizerItemObserver final : public MenuCustomizerItemShortCut
{
public:
	MenuCustomizerItemObserver(IDataItem::Ptr item, const IMenuCustomizer::ItemAbility abilities, IMenuCustomizer::IObserver& observer)
		: MenuCustomizerItemShortCut(std::move(item), abilities, new QShortcut(observer.GetParentWidget()))
		, m_observer { observer }
	{
		connect(m_shortcut, &QShortcut::activated, [this] {
			m_observer.OnHotkeyActivated(m_item->GetData(SettingsItem::Column::Key));
		});
	}

private:
	IMenuCustomizer::IObserver& m_observer;
};

} // namespace

struct UiFactory::Impl
{
	Hypodermic::Container& container;

	mutable std::filesystem::path                inpxFolder;
	mutable std::shared_ptr<ITreeViewController> treeViewController;
	mutable QTreeView*                           treeView { nullptr };
	mutable QAbstractItemView*                   abstractItemView { nullptr };
	mutable QString                              title;
	mutable long long                            authorId { -1 };
	mutable QStackedWidget*                      stackedWidget { nullptr };

	explicit Impl(Hypodermic::Container& container)
		: container(container)
	{
		MenuCustomizerItemBase::SetThemeSeparated(container.resolve<ISettings>()->Get(THEME_SEPARATED, true));
	}
};

UiFactory::UiFactory(Hypodermic::Container& container)
	: m_impl(container)
{
	PLOGV << "UiFactory created";
}

UiFactory::~UiFactory()
{
	PLOGV << "UiFactory destroyed";
}

QObject* UiFactory::GetParentObject(QObject* defaultObject) const noexcept
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetParentObject(defaultObject);
}

QWidget* UiFactory::GetParentWidget(QWidget* defaultWidget) const noexcept
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetParentWidget(defaultWidget);
}

int UiFactory::GetParentWidgetFontSize() const noexcept
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetParentWidgetFontSize();
}

std::shared_ptr<TreeView> UiFactory::CreateTreeViewWidget(const ItemType type) const
{
	m_impl->treeViewController = m_impl->container.resolve<ILogicFactory>()->GetTreeViewController(type);
	return m_impl->container.resolve<TreeView>();
}

std::shared_ptr<IAddCollectionDialog> UiFactory::CreateAddCollectionDialog(std::filesystem::path inpxFolder) const
{
	m_impl->inpxFolder = std::move(inpxFolder);
	return m_impl->container.resolve<IAddCollectionDialog>();
}

std::shared_ptr<QDialog> UiFactory::CreateScriptDialog() const
{
	return m_impl->container.resolve<ScriptDialog>();
}

std::shared_ptr<QDialog> UiFactory::CreateSettingsDialog() const
{
	return m_impl->container.resolve<SettingsDialog>();
}

std::shared_ptr<ITreeViewDelegate> UiFactory::CreateTreeViewDelegateBooks(QTreeView& parent) const
{
	m_impl->treeView = &parent;
	return m_impl->container.resolve<TreeViewDelegateBooks>();
}

std::shared_ptr<ITreeViewDelegate> UiFactory::CreateTreeViewDelegateNavigation(QAbstractItemView& parent) const
{
	m_impl->abstractItemView = &parent;
	return m_impl->container.resolve<TreeViewDelegateNavigation>();
}

std::shared_ptr<QDialog> UiFactory::CreateOpdsDialog() const
{
	return m_impl->container.resolve<OpdsDialog>();
}

std::shared_ptr<QDialog> UiFactory::CreateHotkeyDialog() const
{
	return m_impl->container.resolve<CustomizeMenuDialog>();
}

std::shared_ptr<QDialog> UiFactory::CreateFilterSettingsDialog() const
{
	return m_impl->container.resolve<FilterSettingsDialog>();
}

std::shared_ptr<IComboBoxTextDialog> UiFactory::CreateComboBoxTextDialog(QString title) const
{
	m_impl->title = std::move(title);
	return m_impl->container.resolve<IComboBoxTextDialog>();
}

std::shared_ptr<QMainWindow> UiFactory::CreateQueryWindow() const
{
	return m_impl->container.resolve<QueryWindow>();
}

std::shared_ptr<IClipboard> UiFactory::CreateClipboard() const
{
	return m_impl->container.resolve<IClipboard>();
}

QWidget* UiFactory::CreateFastFilterWidget(const QAbstractItemModel& model, const int column, std::function<void(bool, QVariantList)> callback) const
{
	auto&      container            = m_impl->container;
	const auto parentWidgetProvider = container.resolve<IParentWidgetProvider>();
	auto       settings             = container.resolve<ISettings>();

	switch (column)
	{
		case BookItem::Column::Size:
			return new RangeFilterWidget(model, column, std::move(callback), *parentWidgetProvider, std::move(settings));

		case BookItem::Column::UpdateDate:
			return new DateIntervalFilterWidget(model, column, std::move(callback), *parentWidgetProvider, std::move(settings));

		default:
			break;
	}

	return new FastFilterWidget(model, column, std::move(callback), *parentWidgetProvider, std::move(settings), container.resolve<Util::ItemViewToolTipper>(), container.resolve<Util::ScrollBarController>());
}

QWidget* UiFactory::CreateChangeSizeWidget(const int current, const int minimum, const int maximum, IChangeSizeWidgetObserver* observer) const
{
	return new ChangeSizeDialog(current, minimum, maximum, observer);
}

void UiFactory::ExecMenu(const QStringList& values, std::function<void(int)> callback) const
{
	auto* parent = GetParentWidget(nullptr);
	QMenu menu(parent);
	auto  font = parent->font();
	menu.setFont(font);
	for (auto&& [value, index] : std::views::zip(values, std::views::iota(0)))
		connect(menu.addAction(value), &QAction::triggered, [index, callback] {
			callback(index);
		});
	menu.exec(QCursor::pos());
}

QMenu* UiFactory::CreateCheckableMenu(const std::vector<std::pair<QString, bool>>& values, std::function<void(int, bool)> callback) const
{
	return Util::CreateCheckableMenu(values, std::move(callback), GetParentWidget(nullptr));
}

std::shared_ptr<QIcon> UiFactory::CreateIcon(QByteArray data) const
{
	if (data.isEmpty())
		return {};

	if (data.startsWith("<svg"))
		return std::make_shared<QIcon>(new SvgMemoryIconEngine(std::move(data), *m_impl->container.resolve<ISettings>()));

	if (const auto image = Util::Decode(data); !image.isNull())
		return std::make_shared<QIcon>(QPixmap::fromImage(image));

	return {};
}

QWidget* UiFactory::CreateCollectionCleaner(QStackedWidget* stackedWidget) const
{
	m_impl->stackedWidget = stackedWidget;
	return CreateStackedPage<CollectionCleaner>(m_impl->container, this);
}

QWidget* UiFactory::CreateImageViewer(QStackedWidget* stackedWidget) const
{
	m_impl->stackedWidget = stackedWidget;
	return CreateStackedPage<ImageViewer>(m_impl->container, this);
}

void UiFactory::CreateAuthorReview(const long long id) const
{
	assert(id >= 0 && m_impl->authorId < 0);
	m_impl->authorId = id;
	CreateStackedPage<AuthorReview>(m_impl->container, this);
}

void UiFactory::ExecuteContextMenu(QLineEdit* lineEdit) const
{
	QMenu menu(lineEdit);
	for (const auto& item : IScriptController::s_commandMacros | std::views::values)
	{
		const auto menuItemTitle = QString("%1\t%2").arg(Loc::Tr(IScriptController::s_context, item), item);
		menu.addAction(menuItemTitle, [=, value = QString(item)] {
			auto       currentText     = lineEdit->text();
			const auto currentPosition = lineEdit->cursorPosition();
			lineEdit->setText(currentText.insert(currentPosition, value));
			lineEdit->setCursorPosition(currentPosition + static_cast<int>(value.size()));
		});
	}
	menu.setFont(lineEdit->font());
	menu.exec(QCursor::pos());
}

void UiFactory::ShowAbout() const
{
	auto*       parent = m_impl->container.resolve<IParentWidgetProvider>()->GetWidget();
	QMessageBox msgBox(parent);
	msgBox.setFont(parent->font());
	msgBox.setIcon(QMessageBox::Information);
	msgBox.setWindowTitle(Tr(ABOUT_TITLE));
	msgBox.setTextFormat(Qt::RichText);
	msgBox.setText(
		QString(ABOUT_TEXT)
			.arg(
				Tr(ABOUT_DESCRIPTION),
				Tr(ABOUT_VERSION)
					.arg(GetApplicationVersion(), GIT_HASH, QString("<font size='%1px;'><a href='%2'>%3</a></font>").arg(msgBox.font().pointSize() * 9 / 10).arg(COPY_VERSION_LINK, QChar { 0x29C9 })),
				"https://github.com/heimdallr/books",
				Tr(ABOUT_LICENSE).arg("<a href='https://opensource.org/license/mit'>MIT</a>"),
				GetPersonalBuildString()
			)
	);

	for (auto* label : msgBox.findChildren<QLabel*>())
	{
		label->setOpenExternalLinks(false);
		connect(label, &QLabel::linkActivated, [&](const QString& link) {
			if (link != COPY_VERSION_LINK)
				return (void)QDesktopServices::openUrl(link);

			CreateClipboard()->SetText(QString("%1 (%2)").arg(GetApplicationVersion(), GIT_HASH));
			QToolTip::showText(QCursor::pos(), Tr(VERSION_COPIED));
		});
	}

	msgBox.setStandardButtons(QMessageBox::Ok);
	QStringList text;
	std::ranges::transform(COMPONENTS, std::back_inserter(text), [](const char* str) {
		return Loc::Tr(CONTEXT, str);
	});
	msgBox.setInformativeText(QString(R"(<font size="%1px;">%2</font>)").arg(msgBox.font().pointSize() * 9 / 10).arg(text.join("")));
	msgBox.show();
	Util::MoveToParentCenter(msgBox);
	msgBox.exec();
}

QMessageBox::ButtonRole UiFactory::ShowCustomDialog(
	const QMessageBox::Icon                                         icon,
	const QString&                                                  title,
	const QString&                                                  text,
	const std::vector<std::pair<QMessageBox::ButtonRole, QString>>& buttons,
	const QMessageBox::ButtonRole                                   defaultButton,
	const QString&                                                  detailedText
) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->ShowCustomDialog(icon, title, text, buttons, defaultButton, detailedText);
}

QMessageBox::StandardButton UiFactory::ShowQuestion(Util::DialogInitializer& initializer) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->ShowQuestion(initializer);
}

QMessageBox::StandardButton UiFactory::ShowWarning(Util::DialogInitializer& initializer) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->ShowWarning(initializer);
}

void UiFactory::ShowInfo(const QString& text) const
{
	m_impl->container.resolve<Util::IUiFactory>()->ShowInfo(text);
}

void UiFactory::ShowError(const QString& text) const
{
	m_impl->container.resolve<Util::IUiFactory>()->ShowError(text);
}

QString UiFactory::GetText(const QString& title, const QString& label, const QString& text, const QStringList& comboBoxItems, const QLineEdit::EchoMode mode) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetText(title, label, text, comboBoxItems, mode);
}

std::shared_ptr<QFont> UiFactory::GetFont(const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetFont(title, font, options);
}

std::optional<QColor> UiFactory::GetColor(const QString& title, const QColor& color, const QColorDialog::ColorDialogOptions& options) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetColor(title, color, options);
}

Qt::KeyboardModifiers UiFactory::GetKeyboardModifiers() const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetKeyboardModifiers();
}

QStringList UiFactory::GetOpenFileNames(const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetOpenFileNames(key, title, filter, dir, options);
}

QString UiFactory::GetOpenFileName(const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetOpenFileName(key, title, filter, dir, options);
}

QString UiFactory::GetSaveFileName(const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetSaveFileName(key, title, filter, dir, options);
}

QString UiFactory::GetExistingDirectory(const QString& key, const QString& title, const QString& dir, const QFileDialog::Options& options) const
{
	return m_impl->container.resolve<Util::IUiFactory>()->GetExistingDirectory(key, title, dir, options);
}

std::filesystem::path UiFactory::GetNewCollectionInpxFolder() const noexcept
{
	auto result        = std::move(m_impl->inpxFolder);
	m_impl->inpxFolder = std::filesystem::path {};
	return result;
}

std::shared_ptr<ITreeViewController> UiFactory::GetTreeViewController() const noexcept
{
	assert(m_impl->treeViewController);
	auto result                = std::move(m_impl->treeViewController);
	m_impl->treeViewController = {};
	return result;
}

QTreeView& UiFactory::GetTreeView() const
{
	assert(m_impl->treeView);
	return *m_impl->treeView;
}

QAbstractItemView& UiFactory::GetAbstractItemView() const
{
	assert(m_impl->abstractItemView);
	auto* result             = m_impl->abstractItemView;
	m_impl->abstractItemView = nullptr;
	return *result;
}

QString UiFactory::GetTitle() const noexcept
{
	return std::move(m_impl->title);
}

long long UiFactory::GetAuthorId() const noexcept
{
	assert(m_impl->authorId >= 0);
	const auto result = m_impl->authorId;
	m_impl->authorId  = -1;
	return result;
}

QStackedWidget* UiFactory::GetStackedWidget() const noexcept
{
	auto* result          = m_impl->stackedWidget;
	m_impl->stackedWidget = nullptr;
	return result;
}

std::pair<IDataItem::Ptr, QObject*> UiFactory::AddWidgetToMenuCustomizer(const QString& rootKey, QWidget& widget, const QString& title, const MenuCustomizeFunctor& functor) const
{
	const auto dataItemFactory = m_impl->container.resolve<IDataItemFactory>();

	auto result = dataItemFactory->CreateSettingsItem();
	result->SetData(GetName(rootKey, widget.objectName()), SettingsItem::Column::Key);
	result->SetData(title, SettingsItem::Column::Title);
	functor(std::make_unique<MenuCustomizerItemBase>(result, IMenuCustomizer::ItemAbility::None), &widget);

	for (auto* action : widget.actions())
		if (auto actionItem = AddChild(*dataItemFactory, *result, *action, action->text()))
			functor(std::make_unique<MenuCustomizerItemAction>(std::move(actionItem), IMenuCustomizer::ItemAbility::All, *action), &widget);

	return std::make_pair(std::move(result), &widget);
}

std::pair<IDataItem::Ptr, QObject*> UiFactory::AddMenuBarToMenuCustomizer(const QString& rootKey, QMenuBar& menuBar, const QString& title, const MenuCustomizeFunctor& functor) const
{
	const auto dataItemFactory = m_impl->container.resolve<IDataItemFactory>();

	auto menuBarItem = dataItemFactory->CreateSettingsItem();
	menuBarItem->SetData(GetName(rootKey, menuBar.objectName()), SettingsItem::Column::Key);
	menuBarItem->SetData(title, SettingsItem::Column::Title);
	functor(std::make_unique<MenuCustomizerItemBase>(menuBarItem, IMenuCustomizer::ItemAbility::None), &menuBar);

	const auto enumerate = [&](const QList<QMenu*>& menuList, IDataItem& parent, std::unordered_set<const QAction*>& menuActions, const auto& r) -> void {
		for (const auto* menu : menuList)
		{
			if (menu->title().isEmpty())
				continue;

			menuActions.emplace(menu->menuAction());
			auto child = AddChildObject(*dataItemFactory, parent, *menu, menu->title());
			functor(std::make_unique<MenuCustomizerItemAction>(child, ~IMenuCustomizer::ItemAbility::Hotkey, *menu->menuAction()), &menuBar);

			std::unordered_set<const QAction*> actions;
			r(menu->findChildren<QMenu*>(QString {}, Qt::FindDirectChildrenOnly), *child, actions, r);

			for (auto* action : menu->actions() | std::views::filter([&](const QAction* item) {
									return !(item->isSeparator() || actions.contains(item));
								}))
				if (auto actionItem = AddChild(*dataItemFactory, *child, *action, action->text()))
					functor(std::make_unique<MenuCustomizerItemAction>(std::move(actionItem), IMenuCustomizer::ItemAbility::All, *action), &menuBar);
		}
	};

	std::unordered_set<const QAction*> actions;
	enumerate(menuBar.findChildren<QMenu*>(QString {}, Qt::FindDirectChildrenOnly), *menuBarItem, actions, enumerate);

	return std::make_pair(std::move(menuBarItem), &menuBar);
}

std::pair<IDataItem::Ptr, QObject*> UiFactory::AddComboBoxToMenuCustomizer(const QString& rootKey, QComboBox& comboBox, const QString& title, const MenuCustomizeFunctor& functor) const
{
	const auto dataItemFactory = m_impl->container.resolve<IDataItemFactory>();

	auto comboBoxItem = dataItemFactory->CreateSettingsItem();
	comboBoxItem->SetData(GetName(rootKey, comboBox.objectName()), SettingsItem::Column::Key);
	comboBoxItem->SetData(title, SettingsItem::Column::Title);
	functor(std::make_unique<MenuCustomizerItemBase>(comboBoxItem, IMenuCustomizer::ItemAbility::None), &comboBox);

	for (int i = 0, sz = comboBox.count(); i < sz; ++i)
	{
		auto child = comboBoxItem->AppendChild(dataItemFactory->CreateSettingsItem());
		child->SetData(GetName(comboBoxItem->GetData(SettingsItem::Column::Key), comboBox.itemData(i).toString()), SettingsItem::Column::Key);
		child->SetData(comboBox.itemText(i), SettingsItem::Column::Title);

		functor(std::make_unique<MenuCustomizerItemComboBox>(std::move(child), ~IMenuCustomizer::ItemAbility::Hide, comboBox, i), &comboBox);
	}

	return std::make_pair(std::move(comboBoxItem), &comboBox);
}

IMenuCustomizer::IItem::Ptr UiFactory::CreateMenuCustomizerItem(IDataItem::Ptr item, IMenuCustomizer::IObserver& observer) const
{
	return std::make_unique<MenuCustomizerItemObserver>(std::move(item), IMenuCustomizer::ItemAbility::All, observer);
}

IMenuCustomizer::IItem::Ptr UiFactory::CreateMenuCustomizerItem(QString key) const
{
	const auto dataItemFactory = m_impl->container.resolve<IDataItemFactory>();
	const auto settings        = m_impl->container.resolve<ISettings>();

	auto item = dataItemFactory->CreateSettingsItem();
	item->SetData(std::move(key), SettingsItem::Column::Key);
	auto result = std::unique_ptr<IMenuCustomizer::IItem> { std::make_unique<MenuCustomizerItemBase>(std::move(item), IMenuCustomizer::ItemAbility::None) };

	const auto settingsSubGroup = settings->CreateGroupSettings(GetName(MENU_CUSTOM_ROOT, result->GetItem()->GetData(SettingsItem::Column::Key)));
	result->Setup(*settingsSubGroup, *this);

	return result;
}

void UiFactory::UpdateRecentOpenBookControllerMenu(QMenu& menu) const
{
	static constexpr auto QUERY = R"(with Last(BookId, CreatedAt) as(
select e.BookID, max(e.CreatedAt)
from Export_List_User e
left join Settings s on s.SettingID = {}
where e.ExportType = 0 and e.CreatedAt > coalesce(s.SettingValue, datetime('1974-01-01 11:18:31'))
group by e.BookID
)
select b.BookID, b.Title, (
    select(group_concat(author, ', ')) from (
        select a.LastName || coalesce(' ' || substr(nullif(a.FirstName, ''), 1, 1)||'.', '') || coalesce(substr(nullif(a.MiddleName, ''), 1, 1)||'.', '') author
        from Authors a
        join Author_List l on l.AuthorID = a.AuthorID and l.BookID = b.BookID
        order by l.OrdNum
        limit 3
    )
) Author, l.CreatedAt
from Last l
join Books b on b.BookID = l.BookID
order by l.CreatedAt desc
limit {}
)";

	auto& container = m_impl->container;

	const auto collectionProvider = container.resolve<ICollectionProvider>();
	if (!collectionProvider->ActiveCollectionExists())
		return;

	const auto settings               = container.resolve<ISettings>();
	const auto maxMenuItemCount       = settings->Get(MAX_MENU_ITEM_COUNT_KEY, MAX_MENU_ITEM_DEFAULT);
	auto       menuItemTitleFormat    = settings->Get(MENU_ITEM_TITLE_FORMAT_KEY, MENU_ITEM_TITLE_FORMAT_DEFAULT).replace(R"(\t)", "\t").replace(R"(\n)", "\n");
	auto       menuItemDateTimeFormat = settings->Get(MENU_ITEM_DATETIME_FORMAT_KEY, MENU_ITEM_DATETIME_FORMAT_DEFAULT);

	menu.clear();
	menu.menuAction()->setEnabled(false);
	if (maxMenuItemCount < 1)
		return menu.menuAction()->setVisible(false);

	auto updateRecentBookExecuteCallback = [&](std::vector<std::pair<long long, QString>>&& data) {
		menu.menuAction()->setEnabled(!data.empty());
		menu.clear();
		for (auto&& [id, title] : data)
		{
			const auto* action = menu.addAction(title.replace('&', "&&"));
			connect(action, &QAction::triggered, [this, id] {
				m_impl->container.resolve<IBookInteractor>()->OnRecentBookMenuTriggered(id, {});
			});
		}
		menu.addSeparator();
		const auto* action = menu.addAction(Tr(CLEAR_RECENT_BOOKS));
		connect(action, &QAction::triggered, [this, &menu] {
			m_impl->container.resolve<IDatabaseProvider>()->ExecuteWritable(
				{ "clear recent book list", [&](DB::IDatabaseWritable& db) {
					 const auto tr = db.CreateTransaction();
					 tr->CreateCommand("insert or replace into Settings(SettingID, SettingValue) values(?, datetime(CURRENT_TIMESTAMP, 'localtime'))")
						 ->Execute(std::to_underlying(IDatabaseProvider::Key::RecentBookDateTime));
					 tr->Commit();
					 return [this, &menu](size_t) {
						 UpdateRecentOpenBookControllerMenu(menu);
					 };
				 } }
			);
		});
	};

	container.resolve<IDatabaseProvider>()->Execute(
		{ "Update recent books menu",
		  [queryText                       = std::format(QUERY, std::to_underlying(IDatabaseProvider::Key::RecentBookDateTime), maxMenuItemCount),
		   menuItemTitleFormat             = std::move(menuItemTitleFormat),
		   menuItemDateTimeFormat          = std::move(menuItemDateTimeFormat),
		   updateRecentBookExecuteCallback = std::move(updateRecentBookExecuteCallback)](DB::IDatabase& db) mutable {
			  auto data = [&] {
				  const auto query = db.CreateQuery(queryText);
				  return *query | std::views::transform([&](const auto& item) {
					  const auto dateTime = QDateTime::fromString(query->Get<const char*>(3), MENU_ITEM_DATETIME_FORMAT_DEFAULT).toString(menuItemDateTimeFormat);
					  auto       title    = menuItemTitleFormat;
					  title.replace("%title%", item.template Get<const char*>(1)).replace("%author%", item.template Get<const char*>(2)).replace("%time%", dateTime);
					  return std::make_pair(item.template Get<long long>(0), std::move(title));
				  }) | std::ranges::to<std::vector>();
			  }();

			  return [updateRecentBookExecuteCallback = std::move(updateRecentBookExecuteCallback), data = std::move(data)](size_t) mutable {
				  updateRecentBookExecuteCallback(std::move(data));
			  };
		  } }
	);
}

void UiFactory::SetBackgroundStyleSheet(QWidget& widget, const QString& key) const
{
	const auto settings        = m_impl->container.resolve<ISettings>();
	const auto backgroundColor = GetColor(Tr(SELECT_IMAGE_BACKGROUND_COLOR), [&] {
		if (const auto colorName = settings->Get(key, QString {}); QColor::IS_VALID_COLOR_NAME(colorName))
			return QColor(colorName);
		return QColor { Qt::white };
	}());

	if (!backgroundColor)
	{
		settings->Remove(key);
		widget.setStyleSheet({});
		return;
	}

	const auto colorName = backgroundColor->name();
	settings->Set(key, colorName);
	widget.setStyleSheet(QString(Constant::Settings::BACKGROUND_COLOR_TEMPLATE).arg(colorName));
}

QMetaType::Type GetType(const QVariant& var)
{
	const auto result = static_cast<QMetaType::Type>(TypeId(var));
	return result == QMetaType::QString && IsOneOf(var.toString(), "true", "false") ? QMetaType::Bool : result;
}

template <QMetaType::Type>
QJsonValue ToJsonValueImpl(const QVariant& var) = delete;

template <>
QJsonValue ToJsonValueImpl<QMetaType::Bool>(const QVariant& var)
{
	return var.toString() == "true";
}

template <>
QJsonValue ToJsonValueImpl<QMetaType::QString>(const QVariant& var)
{
	return var.toString();
}

template <>
QJsonValue ToJsonValueImpl<QMetaType::QStringList>(const QVariant& var)
{
	return var.toStringList() | std::ranges::to<QJsonArray>();
}

template <>
QJsonValue ToJsonValueImpl<QMetaType::QByteArray>(const QVariant& var)
{
	return QString::fromUtf8(var.toByteArray().toBase64()).prepend(BASE64_PREFIX);
}

QJsonValue ToJsonValue(const QVariant& var)
{
	static constexpr std::pair<QMetaType::Type, QJsonValue (*)(const QVariant&)> impl[] {
#define ITEM(NAME) { QMetaType::NAME, &ToJsonValueImpl<QMetaType::NAME> }
		ITEM(Bool),
		ITEM(QString),
		ITEM(QStringList),
		ITEM(QByteArray),
#undef ITEM
	};
	return FindSecond(impl, GetType(var))(var);
}

template <QJsonValue::Type>
QVariant FromJsonValueImpl(Q_JSON_VALUE_CONST_REF jsonValue) = delete;

template <>
QVariant FromJsonValueImpl<QJsonValue::Type::Bool>(QT_CONST Q_JSON_VALUE_CONST_REF jsonValue)
{
	return jsonValue.toBool();
}

template <>
QVariant FromJsonValueImpl<QJsonValue::Type::String>(QT_CONST Q_JSON_VALUE_CONST_REF jsonValue)
{
	auto value = jsonValue.toString();
	return value.startsWith(BASE64_PREFIX) ? QVariant::fromValue(QByteArray::fromBase64(QStringView { std::next(value.cbegin(), 7 /*std::size(BASE64_PREFIX)*/), value.cend() }.toUtf8())) : value;
}

template <>
QVariant FromJsonValueImpl<QJsonValue::Type::Array>(QT_CONST Q_JSON_VALUE_CONST_REF jsonValue)
{
	return jsonValue.toArray() | std::views::transform([](const auto item) {
			   return item.toString();
		   })
	     | std::ranges::to<QStringList>();
}

QVariant FromJsonValue(QT_CONST Q_JSON_VALUE_CONST_REF jsonValue)
{
	static constexpr std::pair<QJsonValue::Type, QVariant (*)(Q_JSON_VALUE_CONST_REF)> impl[] {
#define ITEM(NAME) { QJsonValue::Type::NAME, &FromJsonValueImpl<QJsonValue::Type::NAME> }
		ITEM(Bool),
		ITEM(String),
		ITEM(Array),
#undef ITEM
	};
	return FindSecond(impl, jsonValue.type())(jsonValue);
}

void UiFactory::SaveMenuCustomizerSettings() const
{
	const auto path = static_cast<const Util::IUiFactory&>(*this).GetSaveFileName(MENU_SETTINGS_FILE_DIALOG_KEY, Tr(SELECT_MENU_SETTINGS_FILE), Tr(MENU_SETTINGS_FILE_FILTER));
	if (path.isEmpty())
		return;

	QFile file(path);
	if (!file.open(QIODevice::WriteOnly))
		return ShowError(Tr(CANNOT_WRITE).arg(path));

	const auto settings = m_impl->container.resolve<ISettings>();

	QJsonArray values;

	const auto enumerate = [&values](const ISettings& s, const QString& parentName, const QString& name, const auto& r) -> void {
		const auto settingsGroup = s.CreateGroupSettings(name);

		QJsonObject obj;
		for (const auto& key : settingsGroup->GetKeys())
			obj.insert(key, ToJsonValue(settingsGroup->Get(key)));

		const auto key = GetName(parentName, name);

		if (!obj.isEmpty())
		{
			values.append(
				QJsonObject {
					{     ID,            key },
					{ VALUES, std::move(obj) },
			}
			);
		}

		for (const auto& group : settingsGroup->GetGroups())
			r(*settingsGroup, key, group, r);
	};

	const auto group = settings->CreateGroupSettings(Constant::UI);
	enumerate(*group, "", "MenuCustomization", enumerate);

	const auto data = QJsonDocument(values).toJson();
	file.write(data) == data.size() ? ShowInfo(Tr(MENU_SETTINGS_SAVED_OK)) : ShowError(Tr(MENU_SETTINGS_SAVED_FAILED));
}

bool UiFactory::LoadMenuCustomizerSettings() const
{
	const auto path = static_cast<const Util::IUiFactory&>(*this).GetOpenFileName(MENU_SETTINGS_FILE_DIALOG_KEY, Tr(SELECT_MENU_SETTINGS_FILE), Tr(MENU_SETTINGS_FILE_FILTER));
	if (path.isEmpty())
		return false;

	const auto showError = [this](const QString& errorText) {
		ShowError(errorText);
		return false;
	};

	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return showError(Tr(CANNOT_READ).arg(path));

	QJsonParseError parseError;
	const auto      doc = QJsonDocument::fromJson(file.readAll(), &parseError);
	if (parseError.error != QJsonParseError::NoError)
		return showError(parseError.errorString());

	const auto settings = m_impl->container.resolve<ISettings>();
	settings->Remove(MENU_CUSTOM_ROOT);
	const auto group = settings->CreateGroupSettings(Constant::UI);

	for (const auto node : doc.array())
	{
		const auto obj    = node.toObject();
		const auto id     = obj[ID].toString();
		const auto values = obj[VALUES].toObject();
		for (auto it = values.constBegin(), end = values.constEnd(); it != end; ++it)
			group->Set(GetName(id, it.key()), FromJsonValue(it.value()));
	}

	return true;
}
