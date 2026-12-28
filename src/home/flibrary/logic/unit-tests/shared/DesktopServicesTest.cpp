#include <QUrl>

#include <gtest/gtest.h>

#include "interface/logic/IDesktopServices.h"

#include "logic/di_logic.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Flibrary;

using namespace HomeCompa::Test;
using namespace HomeCompa;

struct DesktopServicesTest : testing::Test
{
	DI di { [](Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container) {
		DiLogic(builder, container);
	} };
};

TEST_F(DesktopServicesTest, Stub)
{
	EXPECT_FALSE(di.Resolve<IDesktopServices>()->OpenUrl(QUrl("FakeUrl")));
}

}
