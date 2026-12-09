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

void MessageBox::SetButtons(const QMessageBox::StandardButtons buttons, const QMessageBox::StandardButton defaultButton)
{
	m_impl->setStandardButtons(buttons);
	m_impl->setDefaultButton(defaultButton);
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
