#pragma once

class QString;

namespace HomeCompa::Flibrary {

class IBookInteractor // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IBookInteractor() = default;

public:
	virtual void OnLinkActivated(long long bookId, const QString& parameters) const           = 0;
	virtual void OnDoubleClicked(long long bookId, const QString& parameters) const           = 0;
	virtual void OnRecentBookMenuTriggered(long long bookId, const QString& parameters) const = 0;
};

} // namespace HomeCompa::Flibrary
