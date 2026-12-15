#pragma once

class QMimeData;
class QImage;
class QString;

namespace HomeCompa::Flibrary {

class IClipboard // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IClipboard() = default;

	virtual const QMimeData* GetMimeData() const = 0;

	virtual void SetText(const QString& text)     = 0;
	virtual void SetImage(const QImage& image)    = 0;
	virtual void SetMimeData(QMimeData* mimeData) = 0;
};

} // namespace HomeCompa::Flibrary
