#pragma once

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/ICoverCache.h"
#include "interface/INoSqlRequester.h"
#include "interface/IRequester.h"
#include "interface/logic/IAnnotationController.h"
#include "interface/logic/IAuthorAnnotationController.h"
#include "interface/logic/IBookExtractor.h"
#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/IFilterProvider.h"

class QIODevice;

namespace HomeCompa::Opds {

class Requester final : public IRequester
{
	NON_COPY_MOVABLE(Requester)

public:
	Requester(
		std::shared_ptr<const ISettings>                             settings,
		std::shared_ptr<const Flibrary::ICollectionProvider>         collectionProvider,
		std::shared_ptr<const Flibrary::IDatabaseProvider>           databaseProvider,
		std::shared_ptr<const Flibrary::IAuthorAnnotationController> authorAnnotationController,
		std::shared_ptr<const Flibrary::IFilterProvider>             filterProvider,
		std::shared_ptr<const Flibrary::IBookExtractor>              bookExtractor,
		std::shared_ptr<const ICoverCache>                           coverCache,
		std::shared_ptr<const INoSqlRequester>                       noSqlRequester,
		std::shared_ptr<Flibrary::IAnnotationController>             annotationController
	);
	~Requester() override;

private: // IRequester
	void       Init() const override;
	QByteArray Search(const QString& root, const Parameters& parameters) const override;
	QByteArray GetHistory(const QString& root, const Parameters& parameters) const override;
	QByteArray GetBookText(const QString& root, const Parameters& parameters) const override;

#define OPDS_INVOKER_ITEM(NAME) QByteArray Get##NAME(const QString &root, const Parameters &parameters) const override;
	OPDS_NAVIGATION_ITEMS_X_MACRO
	OPDS_ADDITIONAL_ITEMS_X_MACRO
#undef OPDS_INVOKER_ITEM

private:
	class Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Opds
