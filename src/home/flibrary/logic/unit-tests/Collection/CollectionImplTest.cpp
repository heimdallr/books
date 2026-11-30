#include "logic/Collection/CollectionImpl.h"

#include <gtest/gtest.h>

#include "mock/util/MockSettings.h"

namespace {

using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;

TEST(CollectionImplTest, DefCtor)
{
	EXPECT_NO_THROW(CollectionImpl());
}

TEST(CollectionImplTest, Ctor)
{
	EXPECT_NO_THROW(CollectionImpl("name", "database", "folder", "additional", "inpx"));
	EXPECT_NO_THROW(CollectionImpl("name", "database", "folder\\\\\\", "additional", "inpx"));
}

TEST(CollectionImplTest, GetActive)
{
	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, Get(QString("Collections/current"), testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString())).WillOnce(testing::Return(QString("42")));
	EXPECT_TRUE(CollectionImpl::GetActive(settings).isEmpty());
	EXPECT_EQ(CollectionImpl::GetActive(settings), "42");
}

TEST(CollectionImplTest, SetActive)
{
	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, CreateGroupSettings(QString { "Collections" }))
		.WillOnce([&](const auto&) {
			auto group = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*group, Set(QString { "current" }, QVariant { "id" }, true)).WillOnce(testing::Return(true));
			return group;
		})
		.WillOnce([&](const auto&) {
			auto group = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*group, Remove(QString { "current" }));
			return group;
		});

	EXPECT_NO_THROW(CollectionImpl::SetActive(settings, "id"));
	EXPECT_NO_THROW(CollectionImpl::SetActive(settings, {}));
}

TEST(CollectionImplTest, Remove)
{
	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, CreateGroupSettings(QString { "Collections" })).WillOnce([&](const auto&) {
		auto group = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*group, Remove(QString { "id" }));
		return group;
	});

	EXPECT_NO_THROW(CollectionImpl::Remove(settings, "id"));
}

TEST(CollectionImplTest, Serialize)
{
	CollectionImpl collection("name", "database", "folder", "additional", "inpx");

	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, CreateGroupSettings(QString("Collections/%1").arg(collection.id))).WillOnce([&](const auto&) {
		auto group = std::make_unique<testing::StrictMock<MockSettings>>();

		EXPECT_CALL(*group, Set(QString { "name" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "database" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "folder" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "additional" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "inpx" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "discardedUpdate" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "creationMode" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "destructiveOperationsAllowed" }, testing::_, testing::_));

		return group;
	});

	CollectionImpl::Serialize(collection, settings);
}

TEST(CollectionImplTest, SerializeNoInpx)
{
	CollectionImpl collection("name", "database", "folder", "additional", "");

	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, CreateGroupSettings(QString("Collections/%1").arg(collection.id))).WillOnce([&](const auto&) {
		auto group = std::make_unique<testing::StrictMock<MockSettings>>();

		EXPECT_CALL(*group, Remove(QString("inpx")));
		EXPECT_CALL(*group, Set(QString { "name" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "database" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "folder" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "additional" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "discardedUpdate" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "creationMode" }, testing::_, testing::_));
		EXPECT_CALL(*group, Set(QString { "destructiveOperationsAllowed" }, testing::_, testing::_));

		return group;
	});

	CollectionImpl::Serialize(collection, settings);
}

TEST(CollectionImplTest, DeserializeEmpty)
{
	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, CreateGroupSettings(QString { "Collections" })).WillOnce([&](const auto&) {
		auto group = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*group, GetGroups).WillOnce(testing::Return(QStringList {}));
		return group;
	});

	EXPECT_TRUE(CollectionImpl::Deserialize(settings).empty());
}

TEST(CollectionImplTest, Deserialize)
{
	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, CreateGroupSettings(QString { "Collections" })).WillOnce([&](const auto&) {
		auto group = std::make_unique<testing::StrictMock<MockSettings>>();
		EXPECT_CALL(*group, GetGroups).WillOnce(testing::Return(QStringList {} << "" << "id1" << "id2" << "id3" << "id4" << "id5" << "id6"));

		EXPECT_CALL(*group, HasGroup(QString { "id1" })).WillOnce(testing::Return(false));
		EXPECT_CALL(*group, HasGroup(QString { "id2" })).WillOnce(testing::Return(true));
		EXPECT_CALL(*group, HasGroup(QString { "id3" })).WillOnce(testing::Return(true));
		EXPECT_CALL(*group, HasGroup(QString { "id4" })).WillOnce(testing::Return(true));
		EXPECT_CALL(*group, HasGroup(QString { "id5" })).WillOnce(testing::Return(true));
		EXPECT_CALL(*group, HasGroup(QString { "id6" })).WillOnce(testing::Return(true));

		EXPECT_CALL(*group, Remove(QString { "id2" }));
		EXPECT_CALL(*group, Remove(QString { "id3" }));
		EXPECT_CALL(*group, Remove(QString { "id4" }));
		EXPECT_CALL(*group, Remove(QString { "id5" }));

		EXPECT_CALL(*group, Get(QString { "current" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
		EXPECT_CALL(*group, Set(QString { "current" }, QVariant { "id6" }, true));

        EXPECT_CALL(*group, CreateGroupSettings(QString { "id2" })).WillOnce([](const auto&) {
			auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subGroup, Get(QString { "name" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			return subGroup;
		});

        EXPECT_CALL(*group, CreateGroupSettings(QString { "id3" })).WillOnce([](const auto&) {
			auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subGroup, Get(QString { "name" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "name3" }));
			EXPECT_CALL(*subGroup, Get(QString { "database" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			return subGroup;
		});

        EXPECT_CALL(*group, CreateGroupSettings(QString { "id4" })).WillOnce([](const auto&) {
			auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subGroup, Get(QString { "name" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "name4" }));
			EXPECT_CALL(*subGroup, Get(QString { "database" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "d:/database/file.db" }));
			EXPECT_CALL(*subGroup, Get(QString { "folder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			return subGroup;
		});

        EXPECT_CALL(*group, CreateGroupSettings(QString { "id5" })).WillOnce([](const auto&) {
			auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subGroup, Get(QString { "name" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "name5" }));
			EXPECT_CALL(*subGroup, Get(QString { "database" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "d:/database/file.db" }));
			EXPECT_CALL(*subGroup, Get(QString { "folder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "folder" }));
			EXPECT_CALL(*subGroup, Get(QString { "additional" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "inpx" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "discardedUpdate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "creationMode" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "destructiveOperationsAllowed" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			return subGroup;
		});

        EXPECT_CALL(*group, CreateGroupSettings(QString { "id6" })).WillOnce([](const auto&) {
			auto subGroup = std::make_unique<testing::StrictMock<MockSettings>>();
			EXPECT_CALL(*subGroup, Get(QString { "name" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "name6" }));
			EXPECT_CALL(*subGroup, Get(QString { "database" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "file:my_shared_mem_db?mode=memory&cache=shared" }));
			EXPECT_CALL(*subGroup, Get(QString { "folder" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "folder" }));
			EXPECT_CALL(*subGroup, Get(QString { "additional" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "inpx" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "discardedUpdate" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "creationMode" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			EXPECT_CALL(*subGroup, Get(QString { "destructiveOperationsAllowed" }, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QVariant {}));
			return subGroup;
		});

		return group;
	});

	const auto collections = CollectionImpl::Deserialize(settings);
	EXPECT_EQ(collections.size(), 1);
	EXPECT_EQ(collections.front()->id, "id6");
}

} // namespace
