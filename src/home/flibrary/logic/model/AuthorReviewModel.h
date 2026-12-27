#pragma once

#include <QSortFilterProxyModel>

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IZipFactory.h"

namespace HomeCompa::Flibrary {

class AuthorReviewModel final : public QSortFilterProxyModel
{
	NON_COPY_MOVABLE(AuthorReviewModel)

public:
	AuthorReviewModel(
		const std::shared_ptr<const ISettings>&           settings,
		const std::shared_ptr<const ICollectionProvider>& collectionProvider,
		std::shared_ptr<const IDatabaseProvider>          databaseProvider,
		std::shared_ptr<const IZipFactory>                zipFactory,
		QObject*                                          parent = nullptr
	);
	~AuthorReviewModel() override;

private:
	PropagateConstPtr<QAbstractItemModel> m_source;
};

} // namespace HomeCompa::Flibrary
