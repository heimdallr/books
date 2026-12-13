#pragma once

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IGroupController.h"
#include "interface/logic/INavigationQueryExecutor.h"
#include "interface/ui/IUiFactory.h"

class QString;

namespace HomeCompa::Flibrary {

class GroupController : public IGroupController
{
	NON_COPY_MOVABLE(GroupController)

public:
	GroupController(std::shared_ptr<const IDatabaseProvider> databaseProvider, std::shared_ptr<INavigationQueryExecutor> navigationQueryExecutor, std::shared_ptr<IUiFactory> uiFactory);
	~GroupController() override;

private: // IGroupController
	void CreateNew(Callback callback) const override;
	void Rename(Id id, QString name, Callback callback) const override;
	void Remove(Ids ids, Callback callback) const override;
	void AddToGroup(Id id, Ids ids, Callback callback) const override;
	void MoveToGroup(Id id, Ids ids, Callback callback) const override;
	void RemoveFromGroup(Id id, Ids ids, Callback callback) const override;
	void RemoveBooks(Id id, Ids ids, Callback callback) const override;
	void RemoveAuthors(Id id, Ids ids, Callback callback) const override;
	void RemoveSeries(Id id, Ids ids, Callback callback) const override;
	void RemoveKeywords(Id id, Ids ids, Callback callback) const override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
