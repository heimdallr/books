#pragma once

#include <cstdint>

class QByteArray;
class QIODevice;
class QString;

namespace HomeCompa::Flibrary {

class IFileSystemController // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IFileSystemController() = default;

	[[nodiscard]] virtual bool                       Exists(const QString& path) const                         = 0;
	[[nodiscard]] virtual std::unique_ptr<QIODevice> Create(const QString& path) const                         = 0;
	[[nodiscard]] virtual QByteArray                 Read(const QString& path) const                           = 0;
	virtual int64_t                                  Write(const QString& path, const QByteArray& bytes) const = 0;
	virtual bool                                     Remove(const QString& path) const                         = 0;
};

}
