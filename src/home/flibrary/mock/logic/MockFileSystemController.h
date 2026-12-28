#pragma once

#include <QIODevice>

#include <gmock/gmock.h>

#include "interface/logic/IFileSystemController.h"

namespace HomeCompa::Flibrary::Test {

class MockIODevice : public QIODevice
{
public:
	MOCK_METHOD(bool, DoOpen, (QIODevice::OpenMode mode));

public: // QIODevice
	MOCK_METHOD(qint64, readData, (char* data, qint64 maxlen), (override));
	MOCK_METHOD(qint64, writeData, (const char* data, qint64 len), (override));

	bool open(const QIODevice::OpenMode mode) override
	{
		return DoOpen(mode) && QIODevice::open(mode);
	}
};

class MockFileSystemController : public IFileSystemController
{
public: // IFileSystemController
	MOCK_METHOD(bool, Exists, (const QString& path), (const, override));
	MOCK_METHOD(std::unique_ptr<QIODevice>, Create, (const QString& path), (const, override));
	MOCK_METHOD(QByteArray, Read, (const QString& path), (const, override));
	MOCK_METHOD(int64_t, Write, (const QString& path, const QByteArray& bytes), (const, override));
	MOCK_METHOD(bool, Remove, (const QString& path), (const, override));
};

static_assert(!std::is_abstract_v<MockIODevice>, "MockIODevice is abstract!");
static_assert(!std::is_abstract_v<MockFileSystemController>, "MockFileSystemController is abstract!");

} // namespace HomeCompa::Flibrary::Test
