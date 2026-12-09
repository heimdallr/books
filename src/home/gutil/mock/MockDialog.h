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
	MOCK_METHOD(void, SetButtons, (QMessageBox::StandardButtons buttons, QMessageBox::StandardButton defaultButton), (override));
	MOCK_METHOD(QCheckBox*, AddCheckBox, (const QString& text), (override));
	MOCK_METHOD(void, Show, (), (override));
	MOCK_METHOD(int, Exec, (), (override));
	MOCK_METHOD(QWidget*, GetWidget, (), (override));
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

static_assert(!std::is_abstract_v<MockMessageBox>, "MockMessageBox is abstract!");
static_assert(!std::is_abstract_v<MockInputDialog>, "MockInputDialog is abstract!");

} // namespace HomeCompa::Util::Test
