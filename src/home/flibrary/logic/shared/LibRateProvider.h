#pragma once

#include "fnd/ISettings.h"
#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ICollectionProvider.h"
#include "interface/logic/IDatabaseProvider.h"
#include "interface/logic/ILibRateProvider.h"
#include "interface/logic/IZipFactory.h"

namespace HomeCompa::Flibrary {

class AbstractLibRateProvider : public ILibRateProvider
{
};

class LibRateProviderSimple : public AbstractLibRateProvider
{
private: // ILibRateProvider
	double   GetLibRate(long long bookId, const QString& libRate) const override;
	QVariant GetLibRateString(long long bookId, const QString& libRate) const override;
	QVariant GetForegroundBrush(long long bookId, const QString& libRate) const override;
};

class LibRateProviderDouble : public AbstractLibRateProvider
{
	NON_COPY_MOVABLE(LibRateProviderDouble)

public:
	LibRateProviderDouble(
		const std::shared_ptr<const ISettings>&           settings,
		const std::shared_ptr<const ICollectionProvider>& collectionProvider,
		const std::shared_ptr<const IDatabaseProvider>&   databaseProvider,
		const std::shared_ptr<const IZipFactory>&         zipFactory
	);
	~LibRateProviderDouble() override;

private: // ILibRateProvider
	double   GetLibRate(long long bookId, const QString& libRate) const override;
	QVariant GetLibRateString(long long bookId, const QString& libRate) const override;
	QVariant GetForegroundBrush(long long bookId, const QString& libRate) const override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
