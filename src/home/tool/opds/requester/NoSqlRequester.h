#pragma once

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/ICoverCache.h"
#include "interface/INoSqlRequester.h"
#include "interface/logic/IAnnotationController.h"
#include "interface/logic/IBookExtractor.h"
#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"

namespace HomeCompa::Opds {

class NoSqlRequester final : public INoSqlRequester
{
	NON_COPY_MOVABLE(NoSqlRequester)

public:
	NoSqlRequester(
		const std::shared_ptr<const Flibrary::ILogicFactory>& logicFactory,
		std::shared_ptr<ISettings>                            settings,
		std::shared_ptr<const Flibrary::ICollectionProvider>  collectionProvider,
		std::shared_ptr<const Flibrary::IBookExtractor>       bookExtractor,
		std::shared_ptr<const Flibrary::IDatabaseProvider>    databaseProvider,
		std::shared_ptr<const ICoverCache>                    coverCache,
		std::shared_ptr<Flibrary::IAnnotationController>      annotationController
	);
	~NoSqlRequester() override;

private:
	QByteArray                     GetCover(const QString& bookId) const override;
	QByteArray                     GetCoverThumbnail(const QString& bookId) const override;
	std::pair<QString, QByteArray> GetBook(const QString& bookId, bool restoreImages, const IRequester::Parameters& parameters) const override;
	std::pair<QString, QByteArray> GetBookForDownload(const QString& bookId, bool restoreImages = true, const IRequester::Parameters& parameters = {}) const override;
	std::pair<QString, QByteArray> GetBookForDownloadZip(const QString& bookId, bool restoreImages = true, const IRequester::Parameters& parameters = {}) const override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Opds
