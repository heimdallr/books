#pragma once

#include <functional>

#include "util/BookUtil.h"

namespace HomeCompa::Flibrary {

class IBooksExtractor // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	using Callback = std::function<void(bool)>;
	using Extract  = void (IBooksExtractor::*)(QString, const QString&, Util::ExtractedBooks&&, Callback);

public:
	virtual ~IBooksExtractor() = default;

public:
	virtual void ExtractAsArchives(QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback) = 0;
	virtual void ExtractAsIs(QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback)       = 0;
	virtual void ExtractUnpack(QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback)     = 0;
	virtual void ExtractAsScript(QString folder, const QString& parameter, Util::ExtractedBooks&& books, Callback callback)   = 0;
};

} // namespace HomeCompa::Flibrary
