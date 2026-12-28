#pragma once

#include "interface/logic/IDataItem.h"
#include "interface/logic/ITreeViewController.h"

class QAbstractItemModel;
class QModelIndex;

namespace HomeCompa::Flibrary {

class IBooksContextMenuProvider // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	using Callback = std::function<void(const IDataItem::Ptr& menuItem, const std::set<QString>& ids)>;

public:
	virtual ~IBooksContextMenuProvider() = default;

public:
	virtual void Request(const QModelIndex& index, ITreeViewController::RequestContextMenuOptions options, Callback callback)                                                   = 0;
	virtual void OnContextMenuTriggered(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList, IDataItem::Ptr item, Callback callback) const = 0;
	virtual void AddTreeMenuItems(const IDataItem::Ptr& parent, ITreeViewController::RequestContextMenuOptions options) const                                                   = 0;
};

}
