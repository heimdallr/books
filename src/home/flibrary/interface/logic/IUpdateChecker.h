#pragma once

#include <functional>

namespace HomeCompa::Flibrary {

class IUpdateChecker // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	enum class CheckResult
	{
		Actual,
		TooEarly,
		Error,
		MoreActual,
		Skipped,
		Discarded,
		Installed,
		InstallFailed,
		NotFound,
		NotSaved,
		CannotSave,
		DownloadCancelled,
		Downloaded,
	};
	using Callback = std::function<void(CheckResult)>;

public:
	virtual ~IUpdateChecker()                                  = default;
	virtual void CheckForUpdate(bool force, Callback callback) = 0;
};

} // namespace HomeCompa::Flibrary
