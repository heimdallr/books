#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IDesktopServices.h"

namespace HomeCompa::Flibrary::Test {

class MockDesktopServices : public IDesktopServices
{
public: // IDesktopServices
	MOCK_METHOD(bool, OpenUrl, (const QUrl& url), (const, override));
};

static_assert(!std::is_abstract_v<MockDesktopServices>, "MockDesktopServices is abstract!");

} // namespace HomeCompa::Flibrary::Test
