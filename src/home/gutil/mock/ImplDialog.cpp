#include "ImplDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QInputDialog>
#include <QMessageBox>

using namespace HomeCompa::Util;

MessageBox::MessageBox(const std::shared_ptr<const IParentWidgetProvider>& parentProvider)
	: m_impl(parentProvider->GetWidget())
{
	m_impl->setFont(m_impl->parentWidget() ? m_impl->parentWidget()->font() : QApplication::font());
	m_impl->setTextFormat(Qt::RichText);
}

MessageBox::~MessageBox() = default;

void MessageBox::SetIcon(const QMessageBox::Icon icon)
{
	m_impl->setIcon(icon);
}

void MessageBox::SetTitle(const QString& title)
{
	m_impl->setWindowTitle(title);
}

void MessageBox::SetText(const QString& text)
{
	m_impl->setText(text);
}

void MessageBox::SetDetailedText(const QString& text)
{
	m_impl->setDetailedText(text);
}

void MessageBox::SetButtons(const QMessageBox::StandardButtons buttons)
{
	m_impl->setStandardButtons(buttons);
}

void MessageBox::SetDefaultButton(const QMessageBox::StandardButton defaultButton)
{
	m_impl->setDefaultButton(defaultButton);
}

void MessageBox::SetDefaultButton(QPushButton* defaultButton)
{
	m_impl->setDefaultButton(defaultButton);
}

QPushButton* MessageBox::AddButton(const QString& text, const QMessageBox::ButtonRole role)
{
	return m_impl->addButton(text, role);
}

QCheckBox* MessageBox::AddCheckBox(const QString& text)
{
	auto* checkBox = new QCheckBox(text, m_impl.get());
	m_impl->setCheckBox(checkBox);
	return checkBox;
}

void MessageBox::Show()
{
	m_impl->show();
}

int MessageBox::Exec()
{
	return m_impl->exec();
}

QWidget* MessageBox::GetWidget()
{
	return m_impl.get();
}

QAbstractButton* MessageBox::GetClickedButton() const
{
	return m_impl->clickedButton();
}

InputDialog::InputDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider)
	: m_impl(parentProvider->GetWidget())
{
	m_impl->setFont(m_impl->parentWidget() ? m_impl->parentWidget()->font() : QApplication::font());
}

InputDialog::~InputDialog() = default;

void InputDialog::SetWindowTitle(const QString& title)
{
	m_impl->setWindowTitle(title);
}

void InputDialog::SetLabelText(const QString& labelText)
{
	m_impl->setLabelText(labelText);
}

void InputDialog::SetTextValue(const QString& textValue)
{
	m_impl->setTextValue(textValue);
}

void InputDialog::SetTextEchoMode(const QLineEdit::EchoMode mode)
{
	m_impl->setTextEchoMode(mode);
}

void InputDialog::SetComboBoxItems(const QStringList& comboBoxItems)
{
	m_impl->setComboBoxItems(comboBoxItems);
}

int InputDialog::Exec()
{
	return m_impl->exec();
}

QDialog* InputDialog::GetDialog()
{
	return m_impl.get();
}

QString InputDialog::GetTextValue() const
{
	return m_impl->textValue();
}

FontDialog::FontDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider)
	: m_parent { parentProvider->GetWidget() }
{
}

std::shared_ptr<QFont> FontDialog::GetFont(const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options) const
{
	bool ok = false;
	return std::make_shared<QFont>(QFontDialog::getFont(&ok, font, m_parent, title, options));
}

ColorDialog::ColorDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider)
	: m_parent { parentProvider->GetWidget() }
{
}

std::optional<QColor> ColorDialog::GetColor(const QString& title, const QColor& color, const QColorDialog::ColorDialogOptions& options) const
{
	auto result = QColorDialog::getColor(color, m_parent, title, options);
	return result.isValid() ? std::optional { result } : std::nullopt;
}

FileDialog::FileDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider)
	: m_parent { parentProvider->GetWidget() }
{
}

QStringList FileDialog::GetOpenFileNames(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return QFileDialog::getOpenFileNames(m_parent, title, dir, filter, nullptr, options);
}

QString FileDialog::GetOpenFileName(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return QFileDialog::getOpenFileName(m_parent, title, dir, filter, nullptr, options);
}

QString FileDialog::GetSaveFileName(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const
{
	return QFileDialog::getSaveFileName(m_parent, title, dir, filter, nullptr, options);
}

QString FileDialog::GetExistingDirectory(const QString& title, const QString& dir, const QFileDialog::Options& options) const
{
	return QFileDialog::getExistingDirectory(m_parent, title, dir, options);
}
