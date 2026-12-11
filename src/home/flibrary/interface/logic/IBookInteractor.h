#pragma once

class QString;

namespace HomeCompa::Flibrary {

#define INTERACT_ITEMS_X_MACRO     \
	INTERACT_ITEM(Read)            \
	INTERACT_ITEM(ExtractAsIs)     \
	INTERACT_ITEM(ExtractAsZip)    \
	INTERACT_ITEM(Script)          \
	INTERACT_ITEM(NavigationLink)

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
