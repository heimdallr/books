#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IFileSystemController.h"

namespace HomeCompa::Flibrary::Test {

class MockFileSystemController : public IFileSystemController
{
public: // IFileSystemController
	MOCK_METHOD(bool, Exists, (const QString& path), (const, override));
	MOCK_METHOD(QByteArray, Read, (const QString& path), (const, override));
	MOCK_METHOD(int64_t, Write, (const QString& path, const QByteArray& bytes), (const, override));
};

static_assert(!std::is_abstract_v<MockFileSystemController>, "MockFileSystemController is abstract!");

} // namespace HomeCompa::Flibrary::Test
