#include "di_ui.h"

#include "Hypodermic/Hypodermic.h"
#include "StyleApplier/StyleApplierFactory.h"
#include "dialogs/AddCollectionDialog.h"
#include "dialogs/ComboBoxTextDialog.h"
#include "mock/Clipboard.h"

#include "AlphabetPanel.h"
#include "LineOption.h"
#include "LocaleController.h"
#include "MainWindow.h"
#include "MigrateWindow.h"
#include "UiFactory.h"

namespace HomeCompa::Flibrary {

void DiUi(Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container)
{
	builder.registerType<AddCollectionDialog>().as<IAddCollectionDialog>();
	builder.registerType<Clipboard>().as<IClipboard>();
	builder.registerType<ComboBoxTextDialog>().as<IComboBoxTextDialog>();
	builder.registerType<LineOption>().as<ILineOption>();
	builder.registerType<MainWindow>().as<IMainWindow>().singleInstance();
	builder.registerType<MigrateWindow>().as<IMigrateWindow>();
	builder.registerType<AlphabetPanel>().as<IAlphabetPanel>();
	builder.registerType<LocaleController>().as<ILocaleController>().singleInstance();

	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			return std::make_shared<StyleApplierFactory>(*container, ctx.resolve<ISettings>());
		})
		.as<IStyleApplierFactory>()
		.singleInstance();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::make_shared<UiFactory>(*container);
		})
		.as<IUiFactory>()
		.singleInstance();
}

} // namespace HomeCompa::Flibrary
