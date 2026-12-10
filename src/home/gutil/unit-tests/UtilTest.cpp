#include "gutil/util.h"

#include <QHeaderView>
#include <QMenu>
#include <QTreeView>
#include <QWidget>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "interface/logic/IDataItemFactory.h"
#include "interface/logic/IModelProvider.h"

#include "logic/di_logic.h"
#include "mock/common/MockAbstractItemModel.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;
using namespace HomeCompa::Test;
using namespace HomeCompa::Util;
using namespace HomeCompa;

TEST(GUtil, GetGlobalGeometry)
{
	QWidget parent;
	EXPECT_NO_THROW(std::ignore = GetGlobalGeometry(parent));

	const auto* widget = new QWidget(&parent);
	EXPECT_NO_THROW(std::ignore = GetGlobalGeometry(*widget));
}

TEST(GUtil, SaveHeaderSectionWidth_Empty)
{
	QHeaderView headerView(Qt::Horizontal);

	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, Set).WillOnce([](const QString& key, const QVariant& value, bool) {
		EXPECT_EQ(key, "key");
		EXPECT_TRUE(value.canConvert<QStringList>());
		EXPECT_TRUE(value.toStringList().isEmpty());
		return true;
	});

	EXPECT_NO_THROW(SaveHeaderSectionWidth(headerView, settings, "key"));
}

TEST(GUtil, SaveHeaderSectionWidth)
{
	testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, Set).WillOnce([](const QString& key, const QVariant& value, bool) {
		EXPECT_EQ(key, "key");
		EXPECT_TRUE(value.canConvert<QStringList>());
		EXPECT_EQ(value.toStringList().count(), 4);
		return true;
	});

	testing::StrictMock<MockAbstractItemModel> model;
	EXPECT_CALL(model, columnCount).WillRepeatedly(testing::Return(5));
	QTreeView treeView;
	treeView.setModel(&model);
	treeView.setHeader(new QHeaderView(Qt::Horizontal));

	EXPECT_NO_THROW(SaveHeaderSectionWidth(*treeView.header(), settings, "key"));
}

TEST(GUtil, LoadHeaderSectionWidth_EmptyHeader)
{
	QHeaderView                             headerView(Qt::Horizontal);
	const testing::StrictMock<MockSettings> settings;
	EXPECT_NO_THROW(LoadHeaderSectionWidth(headerView, settings, "key"));
}

TEST(GUtil, LoadHeaderSectionWidth_InvalidSettingsData)
{
	const testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce([](const QString& key, const QVariant& defaultValue) {
		EXPECT_EQ(key, "key");
		EXPECT_FALSE(defaultValue.isValid());
		return QVariant {};
	});

	testing::StrictMock<MockAbstractItemModel> model;
	EXPECT_CALL(model, columnCount).WillRepeatedly(testing::Return(42));
	QTreeView treeView;
	treeView.setModel(&model);
	treeView.setHeader(new QHeaderView(Qt::Horizontal));

	EXPECT_NO_THROW(LoadHeaderSectionWidth(*treeView.header(), settings, "key"));
}

TEST(GUtil, LoadHeaderSectionWidth_NoSettingsData)
{
	const testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce([](const QString& key, const QVariant& defaultValue) {
		EXPECT_EQ(key, "key");
		EXPECT_FALSE(defaultValue.isValid());
		return QStringList {};
	});

	testing::StrictMock<MockAbstractItemModel> model;
	EXPECT_CALL(model, columnCount).WillRepeatedly(testing::Return(42));
	QTreeView treeView;
	treeView.setModel(&model);
	treeView.setHeader(new QHeaderView(Qt::Horizontal));

	EXPECT_NO_THROW(LoadHeaderSectionWidth(*treeView.header(), settings, "key"));
}

TEST(GUtil, LoadHeaderSectionWidth)
{
	const testing::StrictMock<MockSettings> settings;
	EXPECT_CALL(settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce([](const QString& key, const QVariant& defaultValue) {
		EXPECT_EQ(key, "key");
		EXPECT_FALSE(defaultValue.isValid());
		return QStringList {} << "42" << "13" << "107";
	});

	testing::StrictMock<MockAbstractItemModel> model;
	EXPECT_CALL(model, columnCount).WillRepeatedly(testing::Return(42));
	QTreeView treeView;
	treeView.setModel(&model);
	treeView.setHeader(new QHeaderView(Qt::Horizontal));
	treeView.header()->setMinimumSectionSize(38);

	EXPECT_NO_THROW(LoadHeaderSectionWidth(*treeView.header(), settings, "key"));
	EXPECT_EQ(treeView.header()->sectionSize(0), 42);
	EXPECT_EQ(treeView.header()->sectionSize(1), 38);
	EXPECT_EQ(treeView.header()->sectionSize(2), 107);
}

TEST(GUtil, FillTreeContextMenuEmpty)
{
	QMenu                                      menu;
	testing::StrictMock<MockAbstractItemModel> model;
	EXPECT_CALL(model, columnCount).WillRepeatedly(testing::Return(3));
	EXPECT_CALL(model, rowCount).WillRepeatedly(testing::Return(0));
	QTreeView treeView;
	treeView.setModel(&model);

	const auto& result = FillTreeContextMenu(treeView, menu);
	EXPECT_EQ(&result, &menu);
	const auto actions = menu.actions();
	EXPECT_EQ(actions.count(), 2);
	EXPECT_TRUE(std::ranges::none_of(actions, [](const QAction* item) {
		return item->isEnabled();
	}));
}

struct GUtilTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, auto& container) {
		DiLogic(builder, container);
	} };
};

TEST_F(GUtilTest, FillTreeContextMenu)
{
	const auto model = [this] {
		const auto itemFactory = di.Resolve<IDataItemFactory>();
		auto       root        = itemFactory->CreateNavigationItem();

		const auto add = [&](const QString& id) {
			auto& item = root->AppendChild(itemFactory->CreateNavigationItem());
			item->AppendChild(itemFactory->CreateNavigationItem());
			item->SetId(id);
			item->SetData(id);
		};

		add("item1");
		add("item2");

		return di.Resolve<IModelProvider>()->CreateTreeModel(std::move(root));
	}();

	QTreeView treeView;
	treeView.setModel(model.get());

	std::set<int> collapsed, expanded;

	const auto add = [](std::set<int>& set, const QModelIndex& index) {
		if (!index.parent().isValid())
			set.emplace(index.row());
	};

	QObject::connect(&treeView, &QTreeView::collapsed, &treeView, [&](const QModelIndex& index) {
		add(collapsed, index);
	});

	QObject::connect(&treeView, &QTreeView::expanded, &treeView, [&](const QModelIndex& index) {
		add(expanded, index);
	});

	{
		treeView.collapseAll();

		QMenu menu;
		FillTreeContextMenu(treeView, menu);
		const auto actions = menu.actions();
		EXPECT_EQ(actions.count(), 2);
		EXPECT_FALSE(actions.front()->isEnabled());
		EXPECT_TRUE(actions.back()->isEnabled());

		collapsed.clear();
		expanded.clear();

		EXPECT_NO_THROW(actions.back()->trigger());

		EXPECT_TRUE(collapsed.empty());
		EXPECT_EQ(expanded.size(), 2);
		EXPECT_TRUE(expanded.contains(0) && expanded.contains(1));
	}

	{
		QMenu menu;
		FillTreeContextMenu(treeView, menu);
		const auto actions = menu.actions();
		EXPECT_EQ(actions.count(), 2);
		EXPECT_TRUE(actions.front()->isEnabled());
		EXPECT_FALSE(actions.back()->isEnabled());

		collapsed.clear();
		expanded.clear();

		EXPECT_NO_THROW(actions.front()->trigger());

		EXPECT_EQ(collapsed.size(), 2);
		EXPECT_TRUE(collapsed.contains(0) && collapsed.contains(1));
		EXPECT_TRUE(expanded.empty());
	}

	{
		treeView.expand(model->index(0, 0));

		QMenu menu;
		FillTreeContextMenu(treeView, menu);
		const auto actions = menu.actions();
		EXPECT_EQ(actions.count(), 2);
		EXPECT_TRUE(actions.front()->isEnabled());
		EXPECT_TRUE(actions.back()->isEnabled());

		collapsed.clear();
		expanded.clear();

		EXPECT_NO_THROW(actions.front()->trigger());

		EXPECT_EQ(collapsed.size(), 1);
		EXPECT_TRUE(collapsed.contains(0));
		EXPECT_TRUE(expanded.empty());
	}

	{
		treeView.expand(model->index(0, 0));

		QMenu menu;
		FillTreeContextMenu(treeView, menu);
		const auto actions = menu.actions();
		EXPECT_EQ(actions.count(), 2);
		EXPECT_TRUE(actions.front()->isEnabled());
		EXPECT_TRUE(actions.back()->isEnabled());

		collapsed.clear();
		expanded.clear();

		EXPECT_NO_THROW(actions.back()->trigger());

		EXPECT_TRUE(collapsed.empty());
		EXPECT_EQ(expanded.size(), 1);
		EXPECT_TRUE(expanded.contains(1));
	}
}

} // namespace
