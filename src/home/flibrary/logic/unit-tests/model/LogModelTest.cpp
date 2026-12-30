#include "logic/model/LogModel.h"

#include <QAbstractItemModel>
#include <QCoreApplication>
#include <QEventLoop>

#include <gtest/gtest.h>

#include "interface/constants/ProductConstant.h"
#include "interface/logic/LogModelRole.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

#include "log.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

using Role = LogModelRole;

struct LogModelTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };

	LogModelAppender logModelAppender;

	std::shared_ptr<ILogModel> modelWrapper;
	QAbstractItemModel*        model { nullptr };

	void SetUp() override
	{
		modelWrapper = di.Resolve<ILogModel>();
		ASSERT_TRUE(!!modelWrapper);

		model = modelWrapper->GetModel();
		ASSERT_TRUE(!!model);
	}

	void AddItem()
	{
		QEventLoop eventLoop;
		QObject::connect(model, &QAbstractItemModel::rowsInserted, model, [&] {
			eventLoop.exit();
		});
		PLOGI << "hi";
		eventLoop.exec();
	}
};

TEST_F(LogModelTest, AsyncAppend)
{
	EXPECT_EQ(model->rowCount(), 0);
	AddItem();
	EXPECT_EQ(model->rowCount(), 1);
	EXPECT_EQ(model->rowCount(model->index(0, 0)), 0);
}

TEST_F(LogModelTest, SyncAppend)
{
	bool called = false;
	QObject::connect(model, &QAbstractItemModel::rowsInserted, model, [&] {
		called = true;
	});
	for (int i = 0; !called; ++i)
	{
		PLOGI << "hi " << QString::number(i);
		QCoreApplication::processEvents();
	}
	EXPECT_GE(model->rowCount(), 100);
}

TEST_F(LogModelTest, Overflow)
{
	bool called = false;
	QObject::connect(model, &QAbstractItemModel::rowsRemoved, model, [&] {
		called = true;
	});
	for (int i = 0; !called; ++i)
	{
		PLOGI << "hi " << QString::number(i);
		QCoreApplication::processEvents();
	}
	EXPECT_LT(model->rowCount(), Constant::MAX_LOG_SIZE);
	EXPECT_GE(model->rowCount(), Constant::MAX_LOG_SIZE / 2);
}

TEST_F(LogModelTest, Data)
{
	EXPECT_EQ(model->data({}, Role::Severity).value<plog::Severity>(), plog::Severity::info);

	AddItem();

	const auto index = model->index(0, 0);
	ASSERT_TRUE(index.isValid());
	EXPECT_FALSE(index.data().toString().isEmpty());
	EXPECT_EQ(index.data(Role::Severity).value<plog::Severity>(), plog::Severity::info);
	EXPECT_FALSE(index.data(Qt::AccessibleDescriptionRole).isValid());
}

TEST_F(LogModelTest, SetData)
{
	bool called = false;
	QObject::connect(model, &QAbstractItemModel::modelReset, model, [&] {
		called = true;
	});
	AddItem();
	EXPECT_EQ(model->rowCount(), 1);
	EXPECT_FALSE(model->setData(model->index(0, 0), {}));
	EXPECT_TRUE(model->setData({}, {}, Role::Clear));
	EXPECT_TRUE(called);
	EXPECT_EQ(model->rowCount(), 0);
}

TEST_F(LogModelTest, Filter)
{
	EXPECT_TRUE(model->setData({}, plog::Severity::verbose, Role::Severity));

	QEventLoop eventLoop;
	QObject::connect(model, &QAbstractItemModel::rowsInserted, model, [&] {
		eventLoop.exit();
	});
	PLOGF << "fatal";
	PLOGE << "error";
	PLOGW << "warning";
	PLOGI << "info";
	PLOGD << "debug";
	PLOGV << "verbose";
	eventLoop.exec();

	EXPECT_EQ(model->rowCount(), 6);

	EXPECT_TRUE(model->setData({}, plog::Severity::debug, Role::Severity));
	EXPECT_EQ(model->rowCount(), 5);

	EXPECT_TRUE(model->setData({}, plog::Severity::info, Role::Severity));
	EXPECT_EQ(model->rowCount(), 4);

	EXPECT_TRUE(model->setData({}, plog::Severity::warning, Role::Severity));
	EXPECT_EQ(model->rowCount(), 3);

	EXPECT_TRUE(model->setData({}, plog::Severity::error, Role::Severity));
	EXPECT_EQ(model->rowCount(), 2);

	EXPECT_TRUE(model->setData({}, plog::Severity::fatal, Role::Severity));
	EXPECT_EQ(model->rowCount(), 1);

	EXPECT_TRUE(model->setData({}, plog::Severity::none, Role::Severity));
	EXPECT_EQ(model->rowCount(), 0);
}

} // namespace
