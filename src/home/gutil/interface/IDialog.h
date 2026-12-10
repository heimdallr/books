#pragma once

#include <QtWidgets/QColorDialog>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFontDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>

namespace HomeCompa::Util {

struct DialogInitializer
{
	QString                       text;
	QMessageBox::StandardButtons  buttons { QMessageBox::Ok };
	QMessageBox::StandardButton   defaultButton { QMessageBox::NoButton };
	QString                       checkboxText;
	std::optional<Qt::CheckState> checked;
};

class IMessageBox
{
public:
	virtual ~IMessageBox() = default;

	virtual void             SetIcon(QMessageBox::Icon icon)                              = 0;
	virtual void             SetTitle(const QString& title)                               = 0;
	virtual void             SetText(const QString& text)                                 = 0;
	virtual void             SetDetailedText(const QString& text)                         = 0;
	virtual void             SetButtons(QMessageBox::StandardButtons buttons)             = 0;
	virtual void             SetDefaultButton(QMessageBox::StandardButton defaultButton)  = 0;
	virtual void             SetDefaultButton(QPushButton* defaultButton)                 = 0;
	virtual QPushButton*     AddButton(const QString& text, QMessageBox::ButtonRole role) = 0;
	virtual QCheckBox*       AddCheckBox(const QString& text)                             = 0;
	virtual void             Show()                                                       = 0;
	virtual int              Exec()                                                       = 0;
	virtual QWidget*         GetWidget()                                                  = 0;
	virtual QAbstractButton* GetClickedButton() const                                     = 0;
};

class IInputDialog
{
public:
	virtual ~IInputDialog() = default;

	virtual void     SetWindowTitle(const QString& title)               = 0;
	virtual void     SetLabelText(const QString& labelText)             = 0;
	virtual void     SetTextValue(const QString& textValue)             = 0;
	virtual void     SetTextEchoMode(QLineEdit::EchoMode mode)          = 0;
	virtual void     SetComboBoxItems(const QStringList& comboBoxItems) = 0;
	virtual int      Exec()                                             = 0;
	virtual QDialog* GetDialog()                                        = 0;
	virtual QString  GetTextValue() const                               = 0;
};

class IFontDialog
{
public:
	virtual ~IFontDialog() = default;

	virtual std::shared_ptr<QFont> GetFont(const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options) const = 0;
};

class IColorDialog
{
public:
	virtual ~IColorDialog() = default;

	virtual std::optional<QColor> GetColor(const QString& title, const QColor& color = Qt::white, const QColorDialog::ColorDialogOptions& options = {}) const = 0;
};

class IFileDialog
{
public:
	virtual ~IFileDialog() = default;

	virtual QStringList GetOpenFileNames(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const = 0;
	virtual QString     GetOpenFileName(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const  = 0;
	virtual QString     GetSaveFileName(const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options) const  = 0;
	virtual QString     GetExistingDirectory(const QString& title, const QString& dir, const QFileDialog::Options& options) const                    = 0;
};

class IDialog // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IDialog() = default;

	[[nodiscard]] virtual QMessageBox::StandardButton Show(DialogInitializer& initializer) const                                                                                                           = 0;
	[[nodiscard]] virtual QMessageBox::StandardButton Show(QMessageBox::Icon icon, const QString& title, DialogInitializer& initializer) const                                                             = 0;
	[[nodiscard]] virtual QString GetText(const QString& title, const QString& label, const QString& text = {}, const QStringList& comboBoxItems = {}, QLineEdit::EchoMode mode = QLineEdit::Normal) const = 0;
};

#define STANDARD_DIALOG_ITEMS_X_MACRO    \
	STANDARD_DIALOG_ITEM(Error)          \
	STANDARD_DIALOG_ITEM(Info)           \
	STANDARD_DIALOG_ITEM(InputText)      \
	STANDARD_DIALOG_ITEM(Question)       \
	STANDARD_DIALOG_ITEM(Warning)

#define STANDARD_DIALOG_ITEM(NAME) class I##NAME##Dialog : virtual public IDialog {};
STANDARD_DIALOG_ITEMS_X_MACRO
#undef STANDARD_DIALOG_ITEM

} // namespace HomeCompa::Util
