#include "localization.h"

#include <ranges>

#include <QCoreApplication>
#include <QDir>
#include <QLocale>
#include <QTranslator>

#include "fnd/ISettings.h"
#include "fnd/algorithm.h"

#include "constants/SettingsConstant.h"

#include "log.h"

#include "config/locales.h"

namespace HomeCompa::Loc {

namespace {

constexpr auto DISABLED_LOCALES_KEY = "Preferences/DisabledLocales";

}

QString Tr(const char* context, const char* str)
{
	return QCoreApplication::translate(context, str);
}

std::vector<const char*> GetLocales(const ISettings& settings)
{
	const auto disabledLocales = settings.Get(DISABLED_LOCALES_KEY, QString()).split(',', Qt::SkipEmptyParts) | std::views::common | std::ranges::to<Util::QtStringSet<QString, Qt::CaseInsensitive>>();

	const QDir dir = QCoreApplication::applicationDirPath() + "/locales";

	return LOCALES | std::views::filter([&](const char* item) {
			   return !disabledLocales.contains(QString { item }) && !dir.entryList(QStringList() << QString("*_%1.qm").arg(item), QDir::Files).isEmpty();
		   })
	     | std::ranges::to<std::vector>();
}

QString GetLocale(const ISettings& settings)
{
	if (auto locale = settings.Get(Flibrary::Constant::Settings::LOCALE_KEY).toString(); !locale.isEmpty())
		return locale;

	if (const auto it = std::ranges::find_if(
			LOCALES,
			[sysLocale = QLocale::system().name()](const char* item) {
				return sysLocale.startsWith(item);
			}
		);
	    it != std::cend(LOCALES))
		return *it;

	assert(!std::empty(Loc::LOCALES));
	return LOCALES[0];
}

std::vector<PropagateConstPtr<QTranslator>> LoadLocales(const ISettings& settings)
{
	return LoadLocales(GetLocale(settings));
}

std::vector<PropagateConstPtr<QTranslator>> LoadLocales(const QString& locale)
{
	std::vector<PropagateConstPtr<QTranslator>> translators;
	const QDir                                  dir = QCoreApplication::applicationDirPath() + "/locales";

	for (const auto& file : dir.entryList(QStringList() << QString("*_%1.qm").arg(locale), QDir::Files))
	{
		const auto fileName   = dir.absoluteFilePath(file);
		auto&      translator = translators.emplace_back();
		if (translator->load(fileName))
			QCoreApplication::installTranslator(translator.get());
		else
			PLOGE << "Cannot load " << fileName;
	}

	return translators;
}

} // namespace HomeCompa::Loc
