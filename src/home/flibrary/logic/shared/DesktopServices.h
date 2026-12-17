#pragma once

#include "interface/logic/IDesktopServices.h"

namespace HomeCompa::Flibrary {

class DesktopServices final : public IDesktopServices
{
private: // IDesktopServices
	bool OpenUrl(const QUrl& url) const override;
};

}
