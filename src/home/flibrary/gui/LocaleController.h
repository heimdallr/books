#pragma once

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/ui/ILocaleController.h"
#include "interface/ui/IUiFactory.h"

class QMenu;

namespace HomeCompa::Flibrary {

class IBooksModelControllerObserver;

class LocaleController final : public ILocaleController
{
	NON_COPY_MOVABLE(LocaleController)

public:
	LocaleController(std::shared_ptr<ISettings> settings, std::shared_ptr<const IUiFactory> uiFactory);
	~LocaleController() override;

private: // ILocaleController
	const std::vector<const char*>& GetLocales() const noexcept override;
	void                            SetupLanguageMenu(QMenu& menu) override;
	void                            RegisterObserver(IObserver* observer) override;
	void                            UnregisterObserver(IObserver* observer) override;

private:
	class Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
