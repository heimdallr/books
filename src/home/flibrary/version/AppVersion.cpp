#include "AppVersion.h"

#include <ranges>

#include <QStringList>

#include "build.h"

#include "config/version.h"

namespace HomeCompa::Flibrary {

using Getter = std::function<int&(AppVersion&)>;
const Getter GETTERS[] { &AppVersion::major, &AppVersion::minor, &AppVersion::patch, &AppVersion::build };
using ConstGetter = std::function<int(const AppVersion&)>;
const ConstGetter CONST_GETTERS[] { &AppVersion::major, &AppVersion::minor, &AppVersion::patch, &AppVersion::build };

AppVersion AppVersion::FromString(const QString& str)
{
	const auto splitted = str.split('.', Qt::SkipEmptyParts);
	AppVersion result;
	for (auto&& [s, invoker] : std::views::zip(splitted, GETTERS))
	{
		bool       ok    = false;
		const auto value = s.toInt(&ok);
		if (!ok)
			break;
		invoker(result) = value;
	}
	return result;
}

AppVersion AppVersion::Current()
{
	return FromString(GetApplicationVersion());
}

QString AppVersion::ToString(int size) const
{
	assert(major >= 0);
	auto result = QString::number(major);
	if (size < 2 || minor < 0)
		return result;

	result.append('.').append(QString::number(minor));

	if (size < 3 || patch < 0)
		return result;

	result.append('.').append(QString::number(patch));

	if (size < 4 || build < 0)
		return result;

	result.append('.').append(QString::number(build));

	return result;
}

int Compare(const AppVersion& lhs, const AppVersion& rhs, const int size) noexcept
{
	for (int i = 0; i < std::min(size, static_cast<int>(std::size(CONST_GETTERS))); ++i)
	{
		const auto lv = CONST_GETTERS[i](lhs), rv = CONST_GETTERS[i](rhs);
		if (lv < rv)
			return -1;
		if (lv > rv)
			return 1;
	}

	return 0;
}

QString GetApplicationVersion()
{
	return QString("%1.%2").arg(PRODUCT_VERSION).arg(BUILD_NUMBER);
}

} // namespace HomeCompa::Flibrary
