#pragma once

#include <functional>
#include <unordered_set>

namespace HomeCompa::Flibrary {

class IGroupController // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	using Callback = std::function<void(long long)>;
	using Id       = long long;
	using Ids      = std::unordered_set<Id>;

public:
	virtual ~IGroupController() = default;

public:
	virtual void CreateNew(Callback callback) const                       = 0;
	virtual void Rename(Id id, QString name, Callback callback) const     = 0;
	virtual void Remove(Ids ids, Callback callback) const                 = 0;
	virtual void AddToGroup(Id id, Ids ids, Callback callback) const      = 0;
	virtual void MoveToGroup(Id id, Ids ids, Callback callback) const     = 0;
	virtual void RemoveFromGroup(Id id, Ids ids, Callback callback) const = 0;
	virtual void RemoveBooks(Id id, Ids ids, Callback callback) const     = 0;
	virtual void RemoveAuthors(Id id, Ids ids, Callback callback) const   = 0;
	virtual void RemoveSeries(Id id, Ids ids, Callback callback) const    = 0;
	virtual void RemoveKeywords(Id id, Ids ids, Callback callback) const  = 0;
};

} // namespace HomeCompa::Flibrary
