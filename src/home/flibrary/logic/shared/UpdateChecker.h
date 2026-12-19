#pragma once

#include <memory>

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"

#include "interface/logic/IDesktopServices.h"
#include "interface/logic/IFileSystemController.h"
#include "interface/logic/ILogicFactory.h"
#include "interface/logic/IProgressController.h"
#include "interface/logic/IUpdateChecker.h"

#include "gutil/interface/IUiFactory.h"
#include "joke/shared/BaseJokeRequester.h"
#include "platform/PlatformUtil.h"
#include "util/app.h"

namespace HomeCompa::Flibrary {

class UpdateChecker final : public IUpdateChecker
{
	NON_COPY_MOVABLE(UpdateChecker)

public:
	UpdateChecker(
		const std::shared_ptr<const ILogicFactory>&            logicFactory,
		std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider,
		std::shared_ptr<const Util::IApplication>              application,
		std::shared_ptr<const Util::IUiFactory>                uiFactory,
		std::shared_ptr<const IDesktopServices>                desktopServices,
		std::shared_ptr<const IFileSystemController>           fileSystemController,
		std::shared_ptr<Network::IDownloader>                  downloader,
		std::shared_ptr<ISettings>                             settings,
		std::shared_ptr<IMainProgressController>               progressController
	);
	~UpdateChecker() override;

private: // IUpdateChecker
	void CheckForUpdate(bool force, Callback callback) override;

private:
	class Impl;
	std::shared_ptr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
