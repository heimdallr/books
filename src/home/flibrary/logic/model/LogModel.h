#pragma once

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ILogModel.h"

#include "export/logic.h"

class QAbstractItemModel;
class QObject;

namespace HomeCompa::Flibrary {

class LOGIC_EXPORT LogModelAppender
{
	NON_COPY_MOVABLE(LogModelAppender)

public:
	LogModelAppender();
	~LogModelAppender();

private:
	class Impl;
	PropagateConstPtr<Impl> m_impl;
};

class LogModel final : public ILogModel
{
	NON_COPY_MOVABLE(LogModel)

public:
	LogModel();
	~LogModel() override;

private: // ILogModel
	QAbstractItemModel* GetModel() noexcept override;

private:
	PropagateConstPtr<QAbstractItemModel> m_model;
};

} // namespace HomeCompa::Flibrary
