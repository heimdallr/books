#pragma once

#include <gmock/gmock.h>

#include "interface/ui/IClipboard.h"

namespace HomeCompa::Flibrary::Test {

class MockClipboard : public IClipboard
{
public: // IClipboard
	MOCK_METHOD(const QMimeData*, GetMimeData, (), (const, override));
	MOCK_METHOD(void, SetText, (const QString& text), (override));
	MOCK_METHOD(void, SetImage, (const QImage& image), (override));
	MOCK_METHOD(void, SetMimeData, (QMimeData * mimeData), (override));
};

static_assert(!std::is_abstract_v<MockClipboard>, "MockClipboard is abstract!");

} // namespace HomeCompa::Flibrary::Test
