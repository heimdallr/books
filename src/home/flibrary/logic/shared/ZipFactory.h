#pragma once

#include "interface/logic/IZipFactory.h"

namespace HomeCompa::Flibrary {

class ZipFactory final : public IZipFactory
{
private: // IZipFactory
	std::unique_ptr<IZip> ReadFile(const QString& filename, std::shared_ptr<IZip::ProgressCallback> progress) const override;
	std::unique_ptr<IZip> ReadStream(QIODevice& stream, std::shared_ptr<IZip::ProgressCallback> progress) const override;
	std::unique_ptr<IZip> WriteFile(const QString& filename, IZip::Format format, bool appendMode, std::shared_ptr<IZip::ProgressCallback> progress) const override;
	std::unique_ptr<IZip> WriteStream(QIODevice& stream, IZip::Format format, std::shared_ptr<IZip::ProgressCallback> progress) const override;
};

}
