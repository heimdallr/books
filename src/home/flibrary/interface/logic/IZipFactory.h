#pragma once

#include <memory>

#include "zip.h"

namespace HomeCompa::Flibrary {

class IZipFactory // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IZipFactory() = default;

	virtual std::unique_ptr<IZip> ReadFile(const QString& filename, std::shared_ptr<IZip::ProgressCallback> progress = {}) const                                                = 0;
	virtual std::unique_ptr<IZip> ReadStream(QIODevice& stream, std::shared_ptr<IZip::ProgressCallback> progress = {}) const                                                    = 0;
	virtual std::unique_ptr<IZip> WriteFile(const QString& filename, IZip::Format format, bool appendMode = false, std::shared_ptr<IZip::ProgressCallback> progress = {}) const = 0;
	virtual std::unique_ptr<IZip> WriteStream(QIODevice& stream, IZip::Format format, std::shared_ptr<IZip::ProgressCallback> progress = {}) const                              = 0;
};

}
