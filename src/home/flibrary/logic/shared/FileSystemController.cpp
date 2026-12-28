#include "FileSystemController.h"

#include <thread>

#include <QDir>
#include <QFileInfo>

#include "fnd/StrUtil.h"

using namespace HomeCompa::Flibrary;

bool FileSystemController::Exists(const QString& path) const
{
	return QFileInfo(path).exists();
}

std::unique_ptr<QIODevice> FileSystemController::Create(const QString& path) const
{
	return std::make_unique<QFile>(path);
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

bool FileSystemController::Remove(const QString& path) const
{
	if (!QFile::exists(path))
		return true;

	for (int i = 0; i < 20; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50)))
	{
		std::ignore = QFile::remove(path);
		if (!QFile::exists(path))
			return true;
	}

	return false;
}
