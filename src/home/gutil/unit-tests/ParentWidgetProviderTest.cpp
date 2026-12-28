#include <QWidget>

#include <gtest/gtest.h>

#include "gutil/di_gutil.h"
#include "gutil/interface/IParentWidgetProvider.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Test;
using namespace HomeCompa::Util;
using namespace HomeCompa;

struct ParentWidgetProviderTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, auto& container) {
		DiGUtil(builder, container);
	} };
};

TEST_F(ParentWidgetProviderTest, GetSet)
{
	QWidget    widget;
	const auto provider = di.Resolve<IParentWidgetProvider>();
	ASSERT_TRUE(!!provider);
	EXPECT_FALSE(!!provider->GetWidget());
	EXPECT_NO_THROW(provider->SetWidget(&widget));
	EXPECT_EQ(provider->GetWidget(), &widget);
}

} // namespace
