#pragma once

#include <gmock/gmock.h>

namespace HomeCompa::Flibrary::Test {

template <typename ObservableType, typename ObserverType>
class MockObservable : virtual public ObservableType
{
public: // ObservableType
	void RegisterObserver(ObserverType* observer) override
	{
		DoRegisterObserver(observer);
		m_observers.emplace(observer);
	}

	void UnregisterObserver(ObserverType* observer) override
	{
		DoUnregisterObserver(observer);
		m_observers.erase(observer);
	}

public:
	MOCK_METHOD(void, DoRegisterObserver, (ObserverType * observer), ());
	MOCK_METHOD(void, DoUnregisterObserver, (ObserverType * observer), ());

	template <typename F, typename... ARGS>
	void Perform(F function, ARGS&&... args) const
	{
		auto tuple = std::make_tuple(std::forward<ARGS>(args)...);
		for (auto* const observer : m_observers)
			std::apply(
				[&](auto&&... tupleArgs) {
					std::invoke(function, observer, tupleArgs...);
				},
				tuple
			);
	}

private:
	std::unordered_set<ObserverType*> m_observers;
};

} // namespace HomeCompa::Flibrary::Test
