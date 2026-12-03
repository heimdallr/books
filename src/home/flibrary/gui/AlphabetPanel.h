#pragma once

#include <QMainWindow>

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/ui/IAlphabetPanel.h"
#include "interface/ui/ILocaleController.h"
#include "interface/ui/IUiFactory.h"

namespace HomeCompa::Flibrary {

class AlphabetPanel final
    : public QMainWindow
    , public IAlphabetPanel
{
	NON_COPY_MOVABLE(AlphabetPanel)

public:
	AlphabetPanel(const std::shared_ptr<ILocaleController>& localeController, std::shared_ptr<const IUiFactory> uiFactory, std::shared_ptr<ISettings> settings, QWidget* parent = nullptr);
	~AlphabetPanel() override;

private: // QWidget
	void showEvent(QShowEvent* event) override;

private: // IAlphabetPanel
	QWidget*        GetWidget() noexcept override;
	const ToolBars& GetToolBars() const override;
	bool            Visible(const QToolBar* toolBar) const override;
	void            SetVisible(QToolBar* toolBar, bool visible) override;
	void            AddNewAlphabet() override;

	void RegisterObserver(IObserver* observer) override;
	void UnregisterObserver(IObserver* observer) override;

private:
	class Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
