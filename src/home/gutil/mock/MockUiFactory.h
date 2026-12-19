#pragma once

#include <gmock/gmock.h>

#include "gutil/interface/IUiFactory.h"

namespace HomeCompa::Util::Test {

class MockUiFactory : public IUiFactory
{
	using VectorPairOfButtonRoleQString = std::vector<std::pair<QMessageBox::ButtonRole, QString>>;

public: // IUiFactory
	MOCK_METHOD(QObject*, GetParentObject, (QObject * defaultObject), (const, noexcept, override));
	MOCK_METHOD(QWidget*, GetParentWidget, (QWidget * defaultWidget), (const, noexcept, override));
	MOCK_METHOD(int, GetParentWidgetFontSize, (), (const, noexcept, override));
	MOCK_METHOD(
		QMessageBox::ButtonRole,
		ShowCustomDialog,
		(QMessageBox::Icon icon, const QString& title, const QString& text, const VectorPairOfButtonRoleQString& buttons, QMessageBox::ButtonRole defaultButton, const QString& detailedText),
		(const, override)
	);
	MOCK_METHOD(QMessageBox::StandardButton, ShowQuestion, (Util::DialogInitializer & initializer), (const, override));
	MOCK_METHOD(QMessageBox::StandardButton, ShowWarning, (Util::DialogInitializer & initializer), (const, override));
	MOCK_METHOD(void, ShowInfo, (const QString& text), (const, override));
	MOCK_METHOD(void, ShowError, (const QString& text), (const, override));
	MOCK_METHOD(QString, GetText, (const QString& title, const QString& label, const QString& text, const QStringList& comboBoxItems, QLineEdit::EchoMode mode), (const, override));
	MOCK_METHOD(std::shared_ptr<QFont>, GetFont, (const QString& title, const QFont& font, const QFontDialog::FontDialogOptions& options), (const, override));
	MOCK_METHOD(std::optional<QColor>, GetColor, (const QString& title, const QColor& color, const QColorDialog::ColorDialogOptions& options), (const, override));
	MOCK_METHOD(QStringList, GetOpenFileNames, (const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(QString, GetOpenFileName, (const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(QString, GetSaveFileName, (const QString& key, const QString& title, const QString& filter, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(QString, GetExistingDirectory, (const QString& key, const QString& title, const QString& dir, const QFileDialog::Options& options), (const, override));
	MOCK_METHOD(Qt::KeyboardModifiers, GetKeyboardModifiers, (), (const, override));
};

static_assert(!std::is_abstract_v<MockUiFactory>, "MockUiFactory is abstract!");

} // namespace HomeCompa::Util::Test
