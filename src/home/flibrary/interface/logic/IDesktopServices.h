#pragma once

class QUrl;

namespace HomeCompa::Flibrary {

class IDesktopServices // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IDesktopServices()                 = default;
	virtual bool OpenUrl(const QUrl& url) const = 0;
};

} // namespace HomeCompa::Flibrary
