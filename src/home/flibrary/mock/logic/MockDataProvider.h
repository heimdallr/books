#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IDataProvider.h"

namespace HomeCompa::Flibrary::Test {

class MockBookInfoProviderObserver : public IBookInfoProvider::IObserver
{
public: // IBookInfoProvider::IObserver
	MOCK_METHOD(void, OnNavigationModeChanged, (), (override));
	MOCK_METHOD(void, OnBooksSelected, (NavigationMode navigationMode, IDataItem::Ptr root), (override));
};

class MockNavigationInfoProvider : public INavigationInfoProvider
{
public: // IDataProviderDetails::IDataProvider
	MOCK_METHOD(void, RequestBooks, (bool force), (const, override));
	MOCK_METHOD(NavigationMode, GetNavigationMode, (), (const, override));
	MOCK_METHOD(const QString&, GetNavigationID, (), (const, noexcept, override));

public: // INavigationInfoProvider
	MOCK_METHOD(void, SetNavigationId, (QString id, bool force), (override));
	MOCK_METHOD(void, SetNavigationMode, (NavigationMode navigationMode), (override));
	MOCK_METHOD(void, SetNavigationRequestCallback, (Callback callback), (override));
	MOCK_METHOD(void, RequestNavigation, (bool force), (const, override));
};

class MockBookInfoProvider : public IBookInfoProvider
{
public: // IDataProviderDetails::IDataProvider
	MOCK_METHOD(void, RequestBooks, (bool force), (const, override));
	MOCK_METHOD(NavigationMode, GetNavigationMode, (), (const, override));
	MOCK_METHOD(const QString&, GetNavigationID, (), (const, noexcept, override));

public: // IBookInfoProvider
	MOCK_METHOD(void, SetBookRequestCallback, (Callback callback), (override));
	MOCK_METHOD(void, SetBooksViewMode, (ViewMode viewMode), (override));
	MOCK_METHOD(BookInfo, GetBookInfo, (long long id), (const, override));
	MOCK_METHOD(void, RequestRoot, (), (override));

	void RegisterObserver(IObserver* observer) override
	{
		DoRegisterObserver(observer);
		m_observers.emplace(observer);
	}

	void UnregisterObserver(IObserver* observer) override
	{
		DoUnregisterObserver(observer);
		m_observers.erase(observer);
	}

public:
	MOCK_METHOD(void, DoRegisterObserver, (IObserver * observer), ());
	MOCK_METHOD(void, DoUnregisterObserver, (IObserver * observer), ());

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
	std::unordered_set<IObserver*> m_observers;
};

class MockAbstractDataProvider
    : public INavigationInfoProvider
    , public IBookInfoProvider
{
public: // IDataProviderDetails::IDataProvider
	MOCK_METHOD(void, RequestBooks, (bool force), (const, override));
	MOCK_METHOD(NavigationMode, GetNavigationMode, (), (const, override));
	MOCK_METHOD(const QString&, GetNavigationID, (), (const, noexcept, override));

public: // INavigationInfoProvider
	MOCK_METHOD(void, SetNavigationId, (QString id, bool force), (override));
	MOCK_METHOD(void, SetNavigationMode, (NavigationMode navigationMode), (override));
	MOCK_METHOD(void, SetNavigationRequestCallback, (Callback callback), (override));
	MOCK_METHOD(void, RequestNavigation, (bool force), (const, override));

public: // IBookInfoProvider
	MOCK_METHOD(void, SetBookRequestCallback, (Callback callback), (override));
	MOCK_METHOD(void, SetBooksViewMode, (ViewMode viewMode), (override));
	MOCK_METHOD(BookInfo, GetBookInfo, (long long id), (const, override));
	MOCK_METHOD(void, RequestRoot, (), (override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

class MockDataProvider : public MockAbstractDataProvider
{
};

class MockFilterDataProvider : public MockNavigationInfoProvider
{
};

static_assert(!std::is_abstract_v<MockBookInfoProviderObserver>, "MockBookInfoProviderObserver is abstract!");
static_assert(!std::is_abstract_v<MockNavigationInfoProvider>, "MockNavigationInfoProvider is abstract!");
static_assert(!std::is_abstract_v<MockBookInfoProvider>, "MockBookInfoProvider is abstract!");
static_assert(!std::is_abstract_v<MockDataProvider>, "MockDataProvider is abstract!");
static_assert(!std::is_abstract_v<MockFilterDataProvider>, "MockFilterDataProvider is abstract!");

} // namespace HomeCompa::Flibrary::Test
