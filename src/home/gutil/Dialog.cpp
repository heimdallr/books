#include "Dialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QTimer>

#include "interface/localization.h"

#include "Hypodermic/Hypodermic.h"
#include "platformgui/PlatformGuiUtil.h"
#include "utilgui/GeometryRestorable.h"

#include "QtTypes.h"
#include "log.h"

using namespace HomeCompa;
using namespace Util;

namespace {

constexpr auto INPUT_DIALOG_GEOMETRY_KEY = "ui/InputDialog/Geometry";

}

Dialog::Dialog(Hypodermic::Container& container, std::shared_ptr<IParentWidgetProvider> parentProvider, std::shared_ptr<ISettings> settings)
	: m_container { container }
	, m_parentProvider { std::move(parentProvider) }
	, m_settings { std::move(settings) }
{
	PLOGV << "Dialog created";
}

Dialog::~Dialog()
{
	PLOGV << "Dialog destroyed";
}

QMessageBox::StandardButton Dialog::Show(const QMessageBox::Icon icon, const QString& title, DialogInitializer& initializer) const
{
	const auto msgBox = m_container.resolve<IMessageBox>();
	msgBox->SetIcon(icon);
	msgBox->SetTitle(title);
	msgBox->SetText(initializer.text);
	msgBox->SetButtons(initializer.buttons);
	msgBox->SetDefaultButton(initializer.defaultButton);

	if (!initializer.checkboxText.isEmpty())
	{
		auto* checkBox = msgBox->AddCheckBox(initializer.checkboxText);
		QObject::connect(checkBox, &QCheckBox::CHECK_STATE_CHANGED, [&](const CHECK_STATE checkState) {
			initializer.checked = static_cast<Qt::CheckState>(checkState);
		});
	}

	msgBox->Show();
	if (auto* widget = msgBox->GetWidget())
		MoveToParentCenter(*widget);

	return static_cast<QMessageBox::StandardButton>(msgBox->Exec());
}

#define STANDARD_DIALOG_ITEM(NAME)                                                                                                                           \
	NAME##Dialog::NAME##Dialog(Hypodermic::Container& container, std::shared_ptr<IParentWidgetProvider> parentProvider, std::shared_ptr<ISettings> settings) \
		: Dialog(container, std::move(parentProvider), std::move(settings)) {}
STANDARD_DIALOG_ITEMS_X_MACRO
#undef STANDARD_DIALOG_ITEM

#define NO_GET_TEXT(NAME)                                                                                                                                                                      \
	QString NAME##Dialog::GetText(const QString & /*title*/, const QString & /*label*/, const QString & /*text*/, const QStringList & /*comboBoxItems*/, QLineEdit::EchoMode /*mode*/) const { \
		throw std::runtime_error("not implemented");                                                                                                                                           \
	}
NO_GET_TEXT(Error)
NO_GET_TEXT(Info)
NO_GET_TEXT(Question)
NO_GET_TEXT(Warning)
#undef NO_GET_TEXT

#define NO_SHOW(NAME) QMessageBox::StandardButton NAME##Dialog::Show(DialogInitializer &) const { throw std::runtime_error("not implemented"); }
NO_SHOW(InputText)
#undef NO_SHOW

QMessageBox::StandardButton QuestionDialog::Show(DialogInitializer& initializer) const
{
	return Dialog::Show(QMessageBox::Question, Loc::Question(), initializer);
}

QMessageBox::StandardButton WarningDialog::Show(DialogInitializer& initializer) const
{
	return Dialog::Show(QMessageBox::Warning, Loc::Warning(), initializer);
}

QMessageBox::StandardButton InfoDialog::Show(DialogInitializer& initializer) const
{
	return Dialog::Show(QMessageBox::Information, Loc::Information(), initializer);
}

QMessageBox::StandardButton ErrorDialog::Show(DialogInitializer& initializer) const
{
	return Dialog::Show(QMessageBox::Critical, Loc::Error(), initializer);
}

QString InputTextDialog::GetText(const QString& title, const QString& label, const QString& text, const QStringList& comboBoxItems, const QLineEdit::EchoMode mode) const
{
	const auto inputDialog = m_container.resolve<IInputDialog>();
	inputDialog->SetWindowTitle(title);
	inputDialog->SetLabelText(label);
	inputDialog->SetTextEchoMode(mode);
	inputDialog->SetTextValue(text);

	if (!comboBoxItems.isEmpty())
		inputDialog->SetComboBoxItems(comboBoxItems);

	if (auto* dialog = inputDialog->GetDialog())
	{
		QObject::connect(dialog, &QDialog::finished, dialog, [this, dialog] {
			m_settings->Set(INPUT_DIALOG_GEOMETRY_KEY, dialog->geometry());
		});

		QTimer::singleShot(0, dialog, [this, inputDialog] {
			if (auto geometry = m_settings->Get(INPUT_DIALOG_GEOMETRY_KEY); geometry.isValid())
				if (auto* dialog = inputDialog->GetDialog())
					Platform::SetGeometry(*dialog, geometry.toRect());
		});
	}

	return inputDialog->Exec() == QDialog::Accepted ? inputDialog->GetTextValue() : QString {};
}
