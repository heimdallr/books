#pragma once

#include <functional>
#include <set>
#include <vector>

#include "fnd/EnumBitmask.h"
#include "fnd/observer.h"

#include "interface/constants/Enums.h"
#include "interface/logic/IDataItem.h"

class QModelIndex;
class QPoint;
class QAbstractItemModel;
class QString;

namespace HomeCompa::Flibrary {

#define REQUEST_CONTEXT_MENU_ITEMS_X_MACRO                         \
		REQUEST_CONTEXT_MENU_ITEM(IsTree                     , 0 ) \
		REQUEST_CONTEXT_MENU_ITEM(HasExpanded                , 1 ) \
		REQUEST_CONTEXT_MENU_ITEM(HasCollapsed               , 2 ) \
		REQUEST_CONTEXT_MENU_ITEM(NodeExpanded               , 3 ) \
		REQUEST_CONTEXT_MENU_ITEM(NodeCollapsed              , 4 ) \
		REQUEST_CONTEXT_MENU_ITEM(HasSelection               , 5 ) \
		REQUEST_CONTEXT_MENU_ITEM(AllowDestructiveOperations , 6 ) \
		REQUEST_CONTEXT_MENU_ITEM(IsArchive                  , 7 ) \
		REQUEST_CONTEXT_MENU_ITEM(ShowRemoved                , 8 ) \
		REQUEST_CONTEXT_MENU_ITEM(UniFilterEnabled           , 9 ) \
		REQUEST_CONTEXT_MENU_ITEM(HashCompareEnabled         , 10) \
		REQUEST_CONTEXT_MENU_ITEM(NavigationModeIsHistory    , 11)

class ITreeViewController // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	using RequestContextMenuCallback = std::function<void(const QString& id, const IDataItem::Ptr& item, const std::set<QString>& ids)>;
	using CreateNewItem              = std::function<void()>;
	using RemoveItems                = std::function<void(const QList<QModelIndex>& indexList)>;
	enum class RequestContextMenuOptions : uint16_t
	{
		None = 0,
#define REQUEST_CONTEXT_MENU_ITEM(NAME, SHIFT) NAME = 1 << SHIFT,
		REQUEST_CONTEXT_MENU_ITEMS_X_MACRO
#undef REQUEST_CONTEXT_MENU_ITEM
	};

public:
	class IObserver : public Observer
	{
	public:
		virtual void                OnModeChanged(int index)                                              = 0;
		virtual void                OnModelChanged(QAbstractItemModel* model)                             = 0;
		virtual void                OnContextMenuTriggered(const QString& id, const IDataItem::Ptr& item) = 0;
		virtual QAbstractItemModel* GetModel() const noexcept                                             = 0;
		virtual QModelIndex         GetCurrentIndex() const noexcept                                      = 0;
		virtual void                OnRestoreCurrentIdRequested()                                         = 0;
	};

public:
	virtual ~ITreeViewController()                                                                                                                                                      = default;
	[[nodiscard]] virtual const char*                              TrContext() const noexcept                                                                                           = 0;
	[[nodiscard]] virtual std::vector<std::pair<const char*, int>> GetModeNames() const                                                                                                 = 0;
	virtual void                                                   SetMode(const QString& mode)                                                                                         = 0;
	virtual void                                                   RestoreCurrentId()                                                                                                   = 0;
	virtual void                                                   SetCurrentId(ItemType type, QString id, bool force = false)                                                          = 0;
	[[nodiscard]] virtual int                                      GetModeIndex() const                                                                                                 = 0;
	[[nodiscard]] virtual ItemType                                 GetItemType() const noexcept                                                                                         = 0;
	[[nodiscard]] virtual QString                                  GetItemName() const                                                                                                  = 0;
	[[nodiscard]] virtual ViewMode                                 GetViewMode() const noexcept                                                                                         = 0;
	virtual void                                                   RequestContextMenu(const QModelIndex& index, RequestContextMenuOptions options, RequestContextMenuCallback callback) = 0;
	virtual void                                                   OnContextMenuTriggered(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList, IDataItem::Ptr item) = 0;
	virtual void                                                   OnDoubleClicked(const QModelIndex& index) const                                                                                       = 0;
	[[nodiscard]] virtual CreateNewItem                            GetNewItemCreator() const                                                                                                             = 0;
	[[nodiscard]] virtual RemoveItems                              GetRemoveItems() const                                                                                                                = 0;
	[[nodiscard]] virtual const QString&                           GetNavigationId() const noexcept                                                                                                      = 0;
	[[nodiscard]] virtual QAbstractItemModel*                      GetModel() const noexcept                                                                                                             = 0;
	[[nodiscard]] virtual QModelIndex                              GetCurrentIndex() const noexcept                                                                                                      = 0;

	virtual void RegisterObserver(IObserver* observer)   = 0;
	virtual void UnregisterObserver(IObserver* observer) = 0;
};

} // namespace HomeCompa::Flibrary

ENABLE_BITMASK_OPERATORS(HomeCompa::Flibrary::ITreeViewController::RequestContextMenuOptions);
