#include "UiFactory.h"

#include <QApplication>
#include <QFileInfo>
#include <QPushButton>

#include "fnd/FindPair.h"
#include "fnd/ISettings.h"

#include "interface/IDialog.h"
#include "interface/IParentWidgetProvider.h"

#include "Hypodermic/Hypodermic.h"
#include "utilgui/GeometryRestorable.h"

#include "Dialog.h"
#include "log.h"

namespace HomeCompa::Util {

namespace {

constexpr auto RECENT_DIR_KEY = "ui/RecentDir/%1";

class RecentDir
{
public:
	RecentDir(std::shared_ptr<ISettings> settings, const QString& key)
		: m_settings(std::move(settings))
		, m_key(QString(RECENT_DIR_KEY).arg(key))
	{
	}

	QString GetDir(const QString& dir) const
	{
		return dir.isEmpty() ? m_settings->Get(m_key).toString() : dir;
	}

	void SetDir(QString name)
	{
		if (name.isEmpty())
			return;

		if (const QFileInfo fileInfo(name); fileInfo.isFile())
			name = fileInfo.dir().absolutePath();

		m_settings->Set(m_key, name);
	}

private:
	PropagateConstPtr<ISettings, std::shared_ptr> m_settings;
	const QString                                 m_key;
};

QString GetFileSystemObj(std::shared_ptr<ISettings> settings, const QString& key, const QString& dir, const std::function<QString(const QString&)>& f)
{
	RecentDir recentDir(std::move(settings), key);
	auto      result = f(recentDir.GetDir(dir));
	recentDir.SetDir(result);
	return result;
}

} // namespace

struct UiFactory::Impl
{
	Hypodermic::Container& container;

	explicit Impl(Hypodermic::Container& container)
		: container(container)
	{
	}
};

UiFactory::UiFactory(Hypodermic::Container& container)
	: m_impl(container)
{
}

UiFactory::~UiFactory() = default;

QObject* UiFactory::GetParentObject(QObject* defaultObject) const noexcept
{
	if (auto* object = m_impl->container.resolve<IParentWidgetProvider>()->GetWidget())
		return object;
	return defaultObject;
}

QWidget* UiFactory::GetParentWidget(QWidget* defaultWidget) const noexcept
{
	return m_impl->container.resolve<IParentWidgetProvider>()->GetWidget(defaultWidget);
}

int UiFactory::GetParentWidgetFontSize() const noexcept
{
	const auto* parent = GetParentWidget(nullptr);
	const auto  font   = parent ? parent->font() : QApplication::font();
	return font.pointSize();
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
	const auto msgBox = m_impl->container.resolve<IMessageBox>();

	msgBox->SetIcon(icon);
	msgBox->SetTitle(title);
	msgBox->SetText(text);
	msgBox->SetDetailedText(detailedText);

	std::vector<std::pair<QAbstractButton*, QMessageBox::ButtonRole>> msgBoxButtons;
	msgBoxButtons.reserve(buttons.size());
	std::ranges::transform(buttons, std::back_inserter(msgBoxButtons), [&](const auto& item) {
		auto* button = msgBox->AddButton(item.second, item.first);
		if (item.first == defaultButton)
			msgBox->SetDefaultButton(button);
		return std::make_pair(button, item.first);
	});

	auto* widget = msgBox->GetWidget();
	if (widget)
	{
		auto font = widget->font();
		font.setPointSizeF(font.pointSizeF() * 4 / 5);
		for (auto* w : widget->findChildren<QWidget*>())
			w->setFont(font);
	}

	msgBox->Show();
	if (widget)
		MoveToParentCenter(*widget);
	msgBox->Exec();

	return FindSecond(msgBoxButtons, msgBox->GetClickedButton(), QMessageBox::NoRole);
}

QMessageBox::StandardButton UiFactory::ShowQuestion(DialogInitializer& initializer) const
{
	const auto dialog = m_impl->container.resolve<IQuestionDialog>();
	return dialog->Show(initializer);
}

QMessageBox::StandardButton UiFactory::ShowWarning(DialogInitializer& initializer) const
{
	const auto dialog = m_impl->container.resolve<IWarningDialog>();
	return dialog->Show(initializer);
}

void UiFactory::ShowInfo(const QString& text) const
{
	const auto        dialog = m_impl->container.resolve<IInfoDialog>();
	DialogInitializer initializer { text };
	(void)dialog->Show(initializer);
}

void UiFactory::ShowError(const QString& text) const
{
	const auto        dialog = m_impl->container.resolve<IErrorDialog>();
	DialogInitializer initializer { text };
	(void)dialog->Show(initializer);
}

QString UiFactory::GetText(const QString& title, const QString& label, const QString& text, const QStringList& comboBoxItems, const QLineEdit::EchoMode mode) const
{
	const auto dialog = m_impl->container.resolve<IInputTextDialog>();
	return dialog->GetText(title, label, text, comboBoxItems, mode);
}

std::shared_ptr<QFont> UiFactory::GetFont(const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options) const
{
	return m_impl->container.resolve<IFontDialog>()->GetFont(title, font, options);
}

std::optional<QColor> UiFactory::GetColor(const QString& title, const QColor& color, const QColorDialog::ColorDialogOptions& options) const
{
	return m_impl->container.resolve<IColorDialog>()->GetColor(title, color, options);
}

QStringList UiFactory::GetOpenFileNames(const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	auto      settings = m_impl->container.resolve<ISettings>();
	RecentDir recentDir(std::move(settings), key);
	auto      result = m_impl->container.resolve<IFileDialog>()->GetOpenFileNames(title, recentDir.GetDir(dir), filter, options);
	if (!result.isEmpty())
		recentDir.SetDir(result.front());
	return result;
}

QString UiFactory::GetOpenFileName(const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return GetFileSystemObj(m_impl->container.resolve<ISettings>(), key, dir, [&](const QString& recentDir) {
		return m_impl->container.resolve<IFileDialog>()->GetOpenFileName(title, filter, recentDir, options);
	});
}

QString UiFactory::GetSaveFileName(const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return GetFileSystemObj(m_impl->container.resolve<ISettings>(), key, dir, [&](const QString& recentDir) {
		return m_impl->container.resolve<IFileDialog>()->GetSaveFileName(title, filter, recentDir, options);
	});
}

QString UiFactory::GetExistingDirectory(const QString& key, const QString& title, const QString& dir, const QFileDialog::Options& options) const
{
	return GetFileSystemObj(m_impl->container.resolve<ISettings>(), key, dir, [&](const QString& recentDir) {
		return m_impl->container.resolve<IFileDialog>()->GetExistingDirectory(title, recentDir, options);
	});
}

Qt::KeyboardModifiers UiFactory::GetKeyboardModifiers() const
{
	return QGuiApplication::keyboardModifiers();
}

} // namespace HomeCompa::Util
