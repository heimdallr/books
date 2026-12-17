#include "DesktopServices.h"

#include <QDesktopServices>

using namespace HomeCompa::Flibrary;

bool DesktopServices::OpenUrl(const QUrl& url) const
{
	return QDesktopServices::openUrl(url);
}
