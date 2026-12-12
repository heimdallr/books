#pragma once

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/IBookExtractor.h"
#include "interface/logic/IBookInteractor.h"
#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IReaderController.h"
#include "interface/logic/IScriptController.h"
#include "interface/ui/IUiFactory.h"

namespace HomeCompa::Flibrary {

class BookInteractor final : public IBookInteractor
{
	NON_COPY_MOVABLE(BookInteractor)

public:
	BookInteractor(
		const std::shared_ptr<const ILogicFactory>&      logicFactory,
		std::shared_ptr<const IUiFactory>                uiFactory,
		std::shared_ptr<const ISettings>                 settings,
		std::shared_ptr<const IBookExtractor>            bookExtractor,
		std::shared_ptr<const IReaderController>         readerController,
		std::shared_ptr<const IDatabaseProvider>         databaseProvider,
		std::shared_ptr<const ICollectionProvider>       collectionProvider,
		std::shared_ptr<const IScriptControllerProvider> scriptControllerProvider
	);
	~BookInteractor() override;

private:
	void OnLinkActivated(long long bookId, const QString& parameters) const override;
	void OnDoubleClicked(long long bookId, const QString& parameters) const override;
	void OnRecentBookMenuTriggered(long long bookId, const QString& parameters) const override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
