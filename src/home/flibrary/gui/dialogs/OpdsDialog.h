#pragma once

#include <QDialog>

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/IOpdsController.h"
#include "interface/ui/IUiFactory.h"

#include "gutil/interface/IParentWidgetProvider.h"
#include "platform/PlatformUtil.h"

namespace HomeCompa::Flibrary {

class OpdsDialog : public QDialog
{
	NON_COPY_MOVABLE(OpdsDialog)

public:
	OpdsDialog(
		const std::shared_ptr<const IParentWidgetProvider>&           parentWidgetProvider,
		const std::shared_ptr<const Platform::IPlatformUtilProvider>& platformUtilProvider,
		std::shared_ptr<const IUiFactory>                             uiFactory,
		std::shared_ptr<ISettings>                                    settings,
		std::shared_ptr<IOpdsController>                              opdsController,
		QWidget*                                                      parent = nullptr
	);
	~OpdsDialog() override;

private: // QDialog
	int exec() override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
