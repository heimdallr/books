#pragma once

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "gutil/interface/IDialog.h"
#include "gutil/interface/IParentWidgetProvider.h"

class QMessageBox;
class QInputDialog;

namespace HomeCompa::Util {

class MessageBox final : public IMessageBox
{
	NON_COPY_MOVABLE(MessageBox)

public:
	explicit MessageBox(const std::shared_ptr<const IParentWidgetProvider>& parentProvider);
	~MessageBox() override;

private: // IDialog::IMessageBox
	void       SetIcon(const QMessageBox::Icon icon) override;
	void       SetTitle(const QString& title) override;
	void       SetText(const QString& text) override;
	void       SetButtons(const QMessageBox::StandardButtons buttons, const QMessageBox::StandardButton defaultButton) override;
	QCheckBox* AddCheckBox(const QString& text) override;
	void       Show() override;
	int        Exec() override;
	QWidget*   GetWidget() override;

private:
	PropagateConstPtr<QMessageBox> m_impl;
};

class InputDialog final : public IInputDialog
{
	NON_COPY_MOVABLE(InputDialog)

public:
	explicit InputDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider);
	~InputDialog() override;

private: // IInputDialog
	void     SetWindowTitle(const QString& title) override;
	void     SetLabelText(const QString& labelText) override;
	void     SetTextValue(const QString& textValue) override;
	void     SetTextEchoMode(const QLineEdit::EchoMode mode) override;
	void     SetComboBoxItems(const QStringList& comboBoxItems) override;
	int      Exec() override;
	QDialog* GetDialog() override;
	QString  GetTextValue() const override;

private:
	PropagateConstPtr<QInputDialog> m_impl;
};

} // namespace HomeCompa::Util
