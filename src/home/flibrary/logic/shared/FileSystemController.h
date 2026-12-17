#pragma once

#include "interface/logic/IFileSystemController.h"

namespace HomeCompa::Flibrary {

class FileSystemController final : public IFileSystemController
{
private: // IFileSystemController
	bool Exists(const QString& path) const override;
	QByteArray Read(const QString& path) const override;
	int64_t Write(const QString& path, const QByteArray& bytes) const override;
};

}
