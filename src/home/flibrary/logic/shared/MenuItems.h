#pragma once

#include "interface/logic/IDataItem.h"
#include "interface/logic/IGroupController.h"

namespace HomeCompa::DB {

class IDatabase;

}

namespace HomeCompa::Flibrary {

using GroupActionFunction = void (IGroupController::*)(IGroupController::Id id, IGroupController::Ids ids, IGroupController::Callback callback) const;

IDataItem::Ptr AddMenuItem(const IDataItem::Ptr& dst, QString key = {}, QString title = {}, int id = -1);
void           CreateGroupMenu(const IDataItem::Ptr& root, const QString& id, DB::IDatabase& db);
void           ExecuteGroupAction(const IGroupController& controller, GroupActionFunction invoker, IGroupController::Id id, IGroupController::Ids ids, IGroupController::Callback callback);

} // namespace HomeCompa::Flibrary
