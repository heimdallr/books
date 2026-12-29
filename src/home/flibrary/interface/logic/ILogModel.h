#pragma once

class QAbstractItemModel;

namespace HomeCompa::Flibrary {

class ILogModel // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~ILogModel()                            = default;
	virtual QAbstractItemModel* GetModel() noexcept = 0;
};

} // namespace HomeCompa::Flibrary
