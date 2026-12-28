#pragma once

#include "interface/ui/IClipboard.h"

namespace HomeCompa::Flibrary {

class Clipboard final : public IClipboard
{
private: // IClipboard
	const QMimeData* GetMimeData() const override;

	void SetText(const QString& text) override;
	void SetImage(const QImage& image) override;
	void SetMimeData(QMimeData* mimeData) override;
};

}
