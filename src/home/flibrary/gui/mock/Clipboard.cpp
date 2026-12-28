#include "Clipboard.h"

#include <QClipboard>
#include <QGuiApplication>

using namespace HomeCompa::Flibrary;

const QMimeData* Clipboard::GetMimeData() const
{
	return QGuiApplication::clipboard()->mimeData();
}

void Clipboard::SetText(const QString& text)
{
	QGuiApplication::clipboard()->setText(text);
}

void Clipboard::SetImage(const QImage& image)
{
	QGuiApplication::clipboard()->setImage(image);
}

void Clipboard::SetMimeData(QMimeData* mimeData)
{
	QGuiApplication::clipboard()->setMimeData(mimeData);
}
