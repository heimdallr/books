#pragma once

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/ILogController.h"
#include "interface/logic/ILogModel.h"

namespace HomeCompa::Flibrary {

class LogController final : public ILogController
{
	NON_COPY_MOVABLE(LogController)

public:
	LogController(std::shared_ptr<const IDatabaseProvider> databaseProvider, std::shared_ptr<const ICollectionProvider> collectionProvider, std::shared_ptr<ILogModel> model);
	~LogController() override;

private:
	QAbstractItemModel*      GetModel() noexcept override;
	void                     Clear() override;
	std::vector<const char*> GetSeverities() const override;
	int                      GetSeverity() const override;
	void                     SetSeverity(int value) override;
	void                     ShowCollectionStatistics() const override;
	void                     TestColors() const override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
