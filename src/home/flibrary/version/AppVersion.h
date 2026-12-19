#pragma once

class QString;

#include "export/ver.h"

namespace HomeCompa::Flibrary {

struct VER_EXPORT AppVersion
{
	int major { -1 };
	int minor { -1 };
	int patch { -1 };
	int build { -1 };

	static AppVersion FromString(const QString& str);
	static AppVersion Current();
	QString           ToString(int size = 4) const;
};

VER_EXPORT int Compare(const AppVersion& lhs, const AppVersion& rhs, int size = 4) noexcept;

VER_EXPORT QString GetApplicationVersion();

}
