#pragma once

#include "fnd/observer.h"

class QMenu;

namespace HomeCompa::Flibrary {

class ILocaleController
{
public:
	class IObserver : public Observer
	{
	public:
		virtual void OnLocalChanged() = 0;
	};

public:
	virtual ~ILocaleController() = default;

	virtual const std::vector<const char*>& GetLocales() const noexcept = 0;

	virtual void SetupLanguageMenu(QMenu& menu) = 0;

	virtual void RegisterObserver(IObserver*)   = 0;
	virtual void UnregisterObserver(IObserver*) = 0;
};

} // namespace HomeCompa::Flibrary
