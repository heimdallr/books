#include "FileSystemController.h"

#include <QDir>
#include <QFileInfo>

#include "fnd/StrUtil.h"

using namespace HomeCompa::Flibrary;

bool FileSystemController::Exists(const QString& path) const
{
	return QFileInfo(path).exists();
}

QByteArray FileSystemController::Read(const QString& path) const
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray {};
}

int64_t FileSystemController::Write(const QString& path, const QByteArray& bytes) const
{
	const auto dir = QFileInfo(path).dir();
	if (!dir.exists() && !dir.mkpath("."))
		throw std::runtime_error(std::format("Cannot create {}", dir.dirName()));

	QFile file(path);
	return file.open(QIODevice::WriteOnly) ? file.write(bytes) : 0;
}
