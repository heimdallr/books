#include "LocaleController.h"

#include <QActionGroup>
#include <QMenu>

#include "fnd/observable.h"

#include "interface/constants/SettingsConstant.h"
#include "interface/localization.h"

#include "util/SortString.h"

#include "log.h"

namespace HomeCompa::Flibrary {

namespace {

constexpr auto NAME = "name";

}

class LocaleController::Impl : public Observable<IObserver>
{
public:
	explicit Impl(LocaleController& self, std::shared_ptr<ISettings> settings, std::shared_ptr<const IUiFactory> uiFactory)
		: m_self { self }
		, m_settings { std::move(settings) }
		, m_uiFactory { std::move(uiFactory) }
		, m_locales { Loc::GetLocales(*m_settings) }
	{
		m_actionGroup.setExclusive(true);
	}

	const std::vector<const char*>& GetLocales() const noexcept
	{
		return m_locales;
	}

	void SetupLanguageMenu(QMenu& menu)
	{
		if (m_locales.empty())
			return;

		if (m_locales.size() == 1)
			return Util::QStringWrapper::SetLocale(m_locales.front());

		const auto currentLocale = Loc::GetLocale(*m_settings);
		Util::QStringWrapper::SetLocale(currentLocale);
		for (const auto* locale : m_locales)
		{
			auto* action = menu.addAction(Loc::Tr(Loc::Ctx::LANG, locale), [&, locale] {
				SetLocale(locale);
			});
			action->setObjectName(locale);
			action->setProperty(NAME, QString(locale));
			m_actionGroup.addAction(action);
			action->setCheckable(true);
			action->setChecked(currentLocale == locale);
			action->setEnabled(currentLocale != locale);
		}
	}

private:
	void SetLocale(const QString& locale)
	{
		for (auto* action : m_actionGroup.actions())
			action->setEnabled(action->property(NAME).toString() != locale);

		m_settings->Set(Constant::Settings::LOCALE_KEY, locale);

		if (m_uiFactory->ShowQuestion(Loc::Tr(Loc::Ctx::COMMON, Loc::CONFIRM_RESTART), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes)
			Perform(&IObserver::OnLocalChanged);
	}

private:
	LocaleController&                             m_self;
	PropagateConstPtr<ISettings, std::shared_ptr> m_settings;
	std::shared_ptr<const IUiFactory>             m_uiFactory;
	const std::vector<const char*>                m_locales;
	QActionGroup                                  m_actionGroup { nullptr };
};

LocaleController::LocaleController(std::shared_ptr<ISettings> settings, std::shared_ptr<const IUiFactory> uiFactory)
	: m_impl(*this, std::move(settings), std::move(uiFactory))
{
	PLOGV << "LocaleController created";
}

LocaleController::~LocaleController()
{
	PLOGV << "LocaleController destroyed";
}

const std::vector<const char*>& LocaleController::GetLocales() const noexcept
{
	return m_impl->GetLocales();
}

void LocaleController::SetupLanguageMenu(QMenu& menu)
{
	m_impl->SetupLanguageMenu(menu);
}

void LocaleController::RegisterObserver(IObserver* observer)
{
	m_impl->Register(observer);
}

void LocaleController::UnregisterObserver(IObserver* observer)
{
	m_impl->Unregister(observer);
}

} // namespace HomeCompa::Flibrary
