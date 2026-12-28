#pragma once

#include <gmock/gmock.h>

#include "interface/logic/IZipFactory.h"

#include "zip/interface/stream.h"

namespace HomeCompa::Flibrary::Test {

class MockZipStream : public IZip::Stream
{
public: // ZipDetails::Stream
	MOCK_METHOD(QIODevice&, GetStream, (), (override));
};

class MockZip : public IZip
{
	using ReadAllResult = std::unordered_map<QString, QByteArray>;
	using TestResult    = std::expected<void, QString>;

public: // IZip
	MOCK_METHOD(QStringList, GetFileNameList, (), (const, override));
	MOCK_METHOD(size_t, GetFileSize, (const QString& filename), (const, override));
	MOCK_METHOD(const QDateTime&, GetFileTime, (const QString& filename), (const, override));
	MOCK_METHOD(size_t, GetFileIndex, (const QString& filename), (const, override));
	MOCK_METHOD(std::unique_ptr<Stream>, Read, (const QString& filename), (const, override));
	MOCK_METHOD(ReadAllResult, ReadAll, (), (const, override));
	MOCK_METHOD(TestResult, Test, (), (const, noexcept, override));
	MOCK_METHOD(void, SetProperty, (PropertyId id, QVariant value), (override));
	MOCK_METHOD(bool, Write, (const IZipFileProvider& zipFileProvider), (override));
	MOCK_METHOD(bool, Remove, (const std::vector<QString>& fileNames), (override));
};

class MockZipFactory : public IZipFactory
{
public: // IZipFactory
	MOCK_METHOD(std::unique_ptr<IZip>, ReadFile, (const QString& filename, std::shared_ptr<IZip::ProgressCallback> progress), (const, override));
	MOCK_METHOD(std::unique_ptr<IZip>, ReadStream, (QIODevice & stream, std::shared_ptr<IZip::ProgressCallback> progress), (const, override));
	MOCK_METHOD(std::unique_ptr<IZip>, WriteFile, (const QString& filename, IZip::Format format, bool appendMode, std::shared_ptr<IZip::ProgressCallback> progress), (const, override));
	MOCK_METHOD(std::unique_ptr<IZip>, WriteStream, (QIODevice & stream, IZip::Format format, std::shared_ptr<IZip::ProgressCallback> progress), (const, override));
};

static_assert(!std::is_abstract_v<MockZipStream>, "MockZipStream is abstract!");
static_assert(!std::is_abstract_v<MockZip>, "MockZip is abstract!");
static_assert(!std::is_abstract_v<MockZipFactory>, "MockZipFactory is abstract!");

} // namespace HomeCompa::Flibrary::Test
