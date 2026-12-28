#pragma once

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IDesktopServices.h"
#include "interface/logic/IFileSystemController.h"
#include "interface/logic/ILogicFactory.h"
#include "interface/logic/IReaderController.h"
#include "interface/logic/IZipFactory.h"
#include "interface/ui/IUiFactory.h"

#include "platform/PlatformUtil.h"
#include "util/ImageRestore.h"

class QString;

namespace HomeCompa::Flibrary {

struct SetForIdsArg;

class ReaderController final
    : public QObject
    , public IReaderController
{
	Q_OBJECT
	NON_COPY_MOVABLE(ReaderController)

signals:
	void SetUserRate(const SetForIdsArg& args) const;

public:
	ReaderController(
		const std::shared_ptr<const ILogicFactory>&            logicFactory,
		std::shared_ptr<ISettings>                             settings,
		std::shared_ptr<const Util::IImageRestorer>            imageRestorer,
		std::shared_ptr<const ICollectionProvider>             collectionProvider,
		std::shared_ptr<const IUiFactory>                      uiFactory,
		std::shared_ptr<const IDatabaseProvider>               databaseProvider,
		std::shared_ptr<const IDesktopServices>                desktopServices,
		std::shared_ptr<const IZipFactory>                     zipFactory,
		std::shared_ptr<const IFileSystemController>           fileSystemController,
		std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider
	);
	~ReaderController() override;

public: // IReaderController
	void Read(long long id) const override;
	void ReadRandomBook(QString lang) const override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
