#pragma once

#include <QIdentityProxyModel>

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IFileSystemController.h"
#include "interface/logic/IZipFactory.h"

namespace HomeCompa::Flibrary {

class ImageModel final : public QIdentityProxyModel
{
	NON_COPY_MOVABLE(ImageModel)

public:
	ImageModel(
		std::shared_ptr<const ICollectionProvider>   collectionProvider,
		std::shared_ptr<const IDatabaseProvider>     databaseProvider,
		std::shared_ptr<const IFileSystemController> fileSystemController,
		std::shared_ptr<const IZipFactory>           zipFactory
	);
	~ImageModel() override;

protected:
	PropagateConstPtr<QAbstractItemModel> m_model;
};

} // namespace HomeCompa::Flibrary
