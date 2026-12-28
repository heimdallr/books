#pragma once

#include <unordered_set>

#include "fnd/observer.h"

class QMenu;
class QString;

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

	virtual bool IsLocaleEnabled(const QString& locale) const noexcept = 0;

	virtual void SetupLanguageMenu(QMenu& menu) = 0;

	virtual void RegisterObserver(IObserver*)   = 0;
	virtual void UnregisterObserver(IObserver*) = 0;
};

} // namespace HomeCompa::Flibrary
