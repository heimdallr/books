#pragma once

#include <gmock/gmock.h>

#include "gutil/interface/IDialog.h"

namespace HomeCompa::Util::Test {

class MockMessageBox : public IMessageBox
{
public: // IMessageBox
	MOCK_METHOD(void, SetIcon, (QMessageBox::Icon icon), (override));
	MOCK_METHOD(void, SetTitle, (const QString& title), (override));
	MOCK_METHOD(void, SetText, (const QString& text), (override));
	MOCK_METHOD(void, SetDetailedText, (const QString& text), (override));
	MOCK_METHOD(void, SetButtons, (QMessageBox::StandardButtons buttons), (override));
	MOCK_METHOD(void, SetDefaultButton, (QMessageBox::StandardButton defaultButton), (override));
	MOCK_METHOD(void, SetDefaultButton, (QPushButton * defaultButton), (override));
	MOCK_METHOD(QPushButton*, AddButton, (const QString& text, QMessageBox::ButtonRole role), (override));
	MOCK_METHOD(QCheckBox*, AddCheckBox, (const QString& text), (override));
	MOCK_METHOD(void, Show, (), (override));
	MOCK_METHOD(int, Exec, (), (override));
	MOCK_METHOD(QWidget*, GetWidget, (), (override));
	MOCK_METHOD(QAbstractButton*, GetClickedButton, (), (const, override));
};

class MockInputDialog : public IInputDialog
{
public: // IInputDialog
	MOCK_METHOD(void, SetWindowTitle, (const QString& title), (override));
	MOCK_METHOD(void, SetLabelText, (const QString& labelText), (override));
	MOCK_METHOD(void, SetTextValue, (const QString& textValue), (override));
	MOCK_METHOD(void, SetTextEchoMode, (QLineEdit::EchoMode mode), (override));
	MOCK_METHOD(void, SetComboBoxItems, (const QStringList& comboBoxItems), (override));
	MOCK_METHOD(int, Exec, (), (override));
	MOCK_METHOD(QDialog*, GetDialog, (), (override));
	MOCK_METHOD(QString, GetTextValue, (), (const, override));
};

class MockFontDialog : public IFontDialog
{
public: // IFontDialog
	MOCK_METHOD(std::shared_ptr<QFont>, GetFont, (const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options), (const, override));
};

class MockColorDialog : public IColorDialog
{
public: // IColorDialog
	MOCK_METHOD(std::optional<QColor>, GetColor, (const QString& title, const QColor& color, const QColorDialog::ColorDialogOptions& options), (const, override));
};

class MockFileDialog : public IFileDialog
{
public: // IFileDialog
	MOCK_METHOD(QStringList, GetOpenFileNames, (const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(QString, GetOpenFileName, (const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(QString, GetSaveFileName, (const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(QString, GetExistingDirectory, (const QString& title, const QString& dir, const QFileDialog::Options& options), (const, override));
};

static_assert(!std::is_abstract_v<MockMessageBox>, "MockMessageBox is abstract!");
static_assert(!std::is_abstract_v<MockInputDialog>, "MockInputDialog is abstract!");
static_assert(!std::is_abstract_v<MockFontDialog>, "MockFontDialog is abstract!");
static_assert(!std::is_abstract_v<MockColorDialog>, "MockColorDialog is abstract!");
static_assert(!std::is_abstract_v<MockFileDialog>, "MockFileDialog is abstract!");

} // namespace HomeCompa::Util::Test
