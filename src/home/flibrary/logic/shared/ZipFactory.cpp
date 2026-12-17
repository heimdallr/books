#include "ZipFactory.h"

using namespace HomeCompa::Flibrary;
using namespace HomeCompa;

std::unique_ptr<IZip> ZipFactory::ReadFile(const QString& filename, std::shared_ptr<IZip::ProgressCallback> progress) const
{
	return std::make_unique<Zip>(filename, std::move(progress));
}

std::unique_ptr<IZip> ZipFactory::ReadStream(QIODevice& stream, std::shared_ptr<IZip::ProgressCallback> progress) const
{
	return std::make_unique<Zip>(stream, std::move(progress));
}

std::unique_ptr<IZip> ZipFactory::WriteFile(const QString& filename, IZip::Format format, bool appendMode, std::shared_ptr<IZip::ProgressCallback> progress) const
{
	return std::make_unique<Zip>(filename, format, appendMode, std::move(progress));
}

std::unique_ptr<IZip> ZipFactory::WriteStream(QIODevice& stream, IZip::Format format, std::shared_ptr<IZip::ProgressCallback> progress) const
{
	return std::make_unique<Zip>(stream, format, std::move(progress));
}
