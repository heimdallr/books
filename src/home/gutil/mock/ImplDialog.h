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
	void             SetIcon(const QMessageBox::Icon icon) override;
	void             SetTitle(const QString& title) override;
	void             SetText(const QString& text) override;
	void             SetDetailedText(const QString& text) override;
	void             SetButtons(const QMessageBox::StandardButtons buttons) override;
	void             SetDefaultButton(QMessageBox::StandardButton defaultButton) override;
	void             SetDefaultButton(QPushButton* defaultButton) override;
	QPushButton*     AddButton(const QString& text, QMessageBox::ButtonRole role) override;
	QCheckBox*       AddCheckBox(const QString& text) override;
	void             Show() override;
	int              Exec() override;
	QWidget*         GetWidget() override;
	QAbstractButton* GetClickedButton() const override;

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

class FontDialog final : public IFontDialog
{
public:
	explicit FontDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider);

private: // IFontDialog
	std::shared_ptr<QFont> GetFont(const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options) const override;

private:
	QWidget* m_parent;
};

class ColorDialog final : public IColorDialog
{
public:
	explicit ColorDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider);

private: // IColorDialog
	std::optional<QColor> GetColor(const QString& title, const QColor& color, const QColorDialog::ColorDialogOptions& options) const override;

private:
	QWidget* m_parent;
};

class FileDialog final : public IFileDialog
{
public:
	explicit FileDialog(const std::shared_ptr<const IParentWidgetProvider>& parentProvider);

private: // IFileDialog
	QStringList GetOpenFileNames(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const override;
	QString     GetOpenFileName(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const override;
	QString     GetSaveFileName(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const override;
	QString     GetExistingDirectory(const QString& title, const QString& dir, const QFileDialog::Options& options) const override;

private:
	QWidget* m_parent;
};

} // namespace HomeCompa::Util
