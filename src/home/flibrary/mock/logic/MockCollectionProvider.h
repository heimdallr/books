#pragma once
#include <QUuid>

#include <gmock/gmock.h>

#include "interface/logic/ICollectionProvider.h"

#include "util/hash.h"

namespace HomeCompa::Flibrary::Test {

struct CollectionTest final : Collection
{
	CollectionTest()
	{
		id         = "testId";
		name       = "testName";
		m_database = "file:my_shared_mem_db?mode=memory&cache=shared";
	}

	explicit CollectionTest(QString databaseFileName, QString nameValue = {})
	{
		m_database = std::move(databaseFileName);
		name       = nameValue.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : std::move(nameValue);
		id         = Util::md5(m_database.toUtf8());
	}

	void SetFolder(QString folder) noexcept
	{
		m_folder = std::move(folder);
	}

	void SetAdditionalFolder(QString folder) noexcept
	{
		m_additionalFolder = std::move(folder);
	}
};

class MockCollectionsObserver : public ICollectionsObserver
{
public: // ICollectionsObserver
	MOCK_METHOD(void, OnActiveCollectionChanged, (), (override));
	MOCK_METHOD(void, OnNewCollectionCreating, (bool), (override));
};

class MockCollectionProvider : public ICollectionProvider
{
public: // ICollectionProvider
	MOCK_METHOD(bool, IsEmpty, (), (const, noexcept, override));
	MOCK_METHOD(bool, IsCollectionNameExists, (const QString& name), (const, override));
	MOCK_METHOD(QString, GetCollectionDatabaseName, (const QString& databaseFileName), (const, override));
	MOCK_METHOD(std::set<QString>, GetInpxFiles, (const QString& archiveFolder), (const, override));
	MOCK_METHOD(bool, IsCollectionFolderHasInpx, (const QString& archiveFolder), (const, override));
	MOCK_METHOD(Collections&, GetCollections, (), (noexcept, override));
	MOCK_METHOD(const Collections&, GetCollections, (), (const, noexcept, override));
	MOCK_METHOD(Collection&, GetActiveCollection, (), (noexcept, override));
	MOCK_METHOD(const Collection&, GetActiveCollection, (), (const, noexcept, override));
	MOCK_METHOD(bool, ActiveCollectionExists, (), (const, noexcept, override));
	MOCK_METHOD(QString, GetActiveCollectionId, (), (const, noexcept, override));
	MOCK_METHOD(QStringList, GetCollectionStatistics, (DB::IDatabase & db, bool withAdditionalInfo), (const, override));
	MOCK_METHOD(void, RegisterObserver, (ICollectionsObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (ICollectionsObserver * observer), (override));
};

static_assert(!std::is_abstract_v<MockCollectionsObserver>, "MockCollectionsObserver is abstract!");
static_assert(!std::is_abstract_v<MockCollectionProvider>, "MockCollectionProvider is abstract!");

} // namespace HomeCompa::Flibrary::Test
