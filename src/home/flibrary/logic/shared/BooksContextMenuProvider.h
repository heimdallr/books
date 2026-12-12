#pragma once

#include <functional>

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/IBooksContextMenuProvider.h"
#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDataProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/ILogicFactory.h"
#include "interface/logic/IProgressController.h"
#include "interface/logic/IReaderController.h"
#include "interface/logic/IScriptController.h"
#include "interface/ui/IUiFactory.h"

namespace HomeCompa::Flibrary {

class BooksContextMenuProvider final : public IBooksContextMenuProvider
{
	NON_COPY_MOVABLE(BooksContextMenuProvider)

public:
	using Callback = std::function<void(const IDataItem::Ptr& menuItem, const std::set<QString>& ids)>;

public:
	BooksContextMenuProvider(
		const std::shared_ptr<const ILogicFactory>& logicFactory,
		std::shared_ptr<const ISettings>            settings,
		std::shared_ptr<const ICollectionProvider>  collectionProvider,
		std::shared_ptr<const IReaderController>    readerController,
		std::shared_ptr<const IDatabaseProvider>    databaseProvider,
		std::shared_ptr<const IBookInfoProvider>    dataProvider,
		std::shared_ptr<const IUiFactory>           uiFactory,
		std::shared_ptr<IScriptController>          scriptController,
		std::shared_ptr<IMainProgressController>    progressController
	);
	~BooksContextMenuProvider() override;

private: // IBooksContextMenuProvider
	void Request(const QModelIndex& index, ITreeViewController::RequestContextMenuOptions options, Callback callback) override;
	void OnContextMenuTriggered(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList, IDataItem::Ptr item, Callback callback) const override;
	void AddTreeMenuItems(const IDataItem::Ptr& parent, ITreeViewController::RequestContextMenuOptions options) const override;

private:
	class Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
