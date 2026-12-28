#include "di_gutil.h"

#include "Hypodermic/Hypodermic.h"
#include "mock/ImplDialog.h"

#include "Dialog.h"
#include "ParentWidgetProvider.h"
#include "UiFactory.h"

namespace HomeCompa::Util {

namespace {

template <typename T, typename I>
void RegisterDialogInstance(Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container)
{
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			return std::make_shared<T>(*container, ctx.resolve<IParentWidgetProvider>(), ctx.resolve<ISettings>());
		})
		.template as<I>();
}

} // namespace

void DiGUtil(Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container)
{
	builder.registerType<ParentWidgetProvider>().as<IParentWidgetProvider>().singleInstance();
	builder.registerType<MessageBox>().as<IMessageBox>();
	builder.registerType<InputDialog>().as<IInputDialog>();
	builder.registerType<FontDialog>().as<IFontDialog>();
	builder.registerType<ColorDialog>().as<IColorDialog>();
	builder.registerType<FileDialog>().as<IFileDialog>();

#define STANDARD_DIALOG_ITEM(NAME) RegisterDialogInstance<NAME##Dialog, I##NAME##Dialog>(builder, container);
	STANDARD_DIALOG_ITEMS_X_MACRO
#undef STANDARD_DIALOG_ITEM

	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::make_shared<UiFactory>(*container);
		})
		.as<IUiFactory>()
		.singleInstance();
}

} // namespace HomeCompa::Util
