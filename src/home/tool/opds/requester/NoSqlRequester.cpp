#include "NoSqlRequester.h"

#include <QBuffer>
#include <QByteArray>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QIODevice>
#include <QStandardPaths>
#include <QUuid>

#include "fnd/ScopedCall.h"

#include "database/interface/ICommand.h"
#include "database/interface/IDatabase.h"
#include "database/interface/ITransaction.h"

#include "interface/constants/ExportStat.h"
#include "interface/localization.h"

#include "util/AnnotationControllerObserver.h"
#include "util/ImageRestore.h"
#include "util/ImageUtil.h"
#include "util/ProcessWrapper.h"

#include "Constant.h"
#include "log.h"
#include "zip.h"

using namespace HomeCompa::Opds;
using namespace HomeCompa;

namespace {

constexpr auto EXPORT_ENCODING_KEY         = "Preferences/Export/Encoding/web";
constexpr auto ENABLE_DOWNLOAD_HISTORY_KEY = "Preferences/opds/history/enabled";

QByteArray Decompress(const QString& path, const QString& archive, const QString& fileName, const bool restoreImages, const ISettings& settings)
{
	const Zip  unzip(path + "/" + archive);
	const auto stream = unzip.Read(fileName);
	if (!restoreImages)
		return stream->GetStream().readAll();

	QByteArray data;
	{
		QBuffer          buffer(&data);
		const ScopedCall bufferGuard(
			[&] {
				buffer.open(QIODevice::WriteOnly);
			},
			[&] {
				buffer.close();
			}
		);
		buffer.write(Util::ImageRestorer().PrepareToExport(stream->GetStream(), path + "/" + archive, fileName, settings, settings.Get(EXPORT_ENCODING_KEY, QString { "utf-8" })));
	}
	return data;
}

QByteArray Compress(const QByteArray& data, QString fileName)
{
	QByteArray zippedData;
	{
		QBuffer          buffer(&zippedData);
		const ScopedCall bufferGuard(
			[&] {
				buffer.open(QIODevice::WriteOnly);
			},
			[&] {
				buffer.close();
			}
		);
		buffer.open(QIODevice::WriteOnly);
		Zip  zip(buffer, Zip::Format::Zip);
		auto zipFiles = Zip::CreateZipFileController();
		zipFiles->AddFile(std::move(fileName), data);
		zip.Write(*zipFiles);
	}
	return zippedData;
}

} // namespace

struct NoSqlRequester::Impl
{
	std::weak_ptr<const Flibrary::ILogicFactory>         logicFactory;
	std::shared_ptr<ISettings>                           settings;
	std::shared_ptr<const Flibrary::ICollectionProvider> collectionProvider;
	std::shared_ptr<const Flibrary::IBookExtractor>      bookExtractor;
	std::shared_ptr<const Flibrary::IDatabaseProvider>   databaseProvider;
	std::shared_ptr<const ICoverCache>                   coverCache;
	std::shared_ptr<Flibrary::IAnnotationController>     annotationController;

	QByteArray GetCoverThumbnail(const QString& bookId) const
	{
		if (auto result = coverCache->Get(bookId); !result.isEmpty())
			return result;

		QByteArray result;

		AnnotationControllerObserver::Request(*annotationController, bookId, [&](const Flibrary::IAnnotationController::IDataProvider& dataProvider) {
			if (const auto& covers = dataProvider.GetCovers(); !covers.empty())
				return (void)(result = std::move(Util::Recode(covers.front().bytes).first));

			QFile                       file(":/images/book.png");
			[[maybe_unused]] const auto ok = file.open(QIODevice::ReadOnly);
			assert(ok);
			result = file.readAll();
		});

		return result;
	}

	std::tuple<QString, QString, QByteArray> GetBook(const QString& bookId, bool restoreImages, const IRequester::Parameters& parameters, const Flibrary::ExportStat::Type exportStat) const
	{
		auto book           = bookExtractor->GetExtractedBook(bookId);
		auto outputFileName = bookExtractor->GetFileName(book);

		auto settingsCopy = settings;
		if (!restoreImages && book.file.endsWith(".epub", Qt::CaseInsensitive))
		{
			restoreImages = true;
			settingsCopy  = Flibrary::ILogicFactory::Lock(logicFactory)
			                    ->CreateSettingsDecorator(
									std::move(settingsCopy),
									{
										{  Export::REMOVE_COVER_KEY, true },
										{ Export::REMOVE_IMAGES_KEY, true }
            }
								);
		}

		auto data = Decompress(collectionProvider->GetActiveCollection().GetFolder(), book.folder, book.file, restoreImages, *settingsCopy);

		Convert(outputFileName, data, GetProfileRoot(*settings, IRequester::GetParameter(parameters, CONVERTER_PROFILE)));

		if (!data.isEmpty() && settings->Get(ENABLE_DOWNLOAD_HISTORY_KEY, false))
		{
			databaseProvider->ExecuteWritable({ "write export statistics", [exportStat, bookId](DB::IDatabaseWritable& db) {
												   const auto tr = db.CreateTransaction();
												   tr->CreateCommand(Flibrary::ExportStat::INSERT_QUERY)->Execute(bookId, exportStat);
												   tr->Commit();
												   return [](size_t) {
												   };
											   } });
		}

		const QFileInfo fileInfo(outputFileName);
		const QFileInfo bookFileInfo(book.file);

		return std::make_tuple(QString("%1.%2").arg(bookFileInfo.completeBaseName(), fileInfo.suffix()), fileInfo.fileName(), std::move(data));
	}

private:
	void Convert(QString& outputFileName, QByteArray& data, const QString& settingsRoot) const
	{
		const auto getParameter = [&](const QString& parameter, const QString& defaultValue = {}) {
			return settings->Get(QString("%1/%2").arg(settingsRoot, parameter), defaultValue);
		};

		const auto command = getParameter(CONVERTER_COMMAND);
		if (command.isEmpty())
			return;

		const QFileInfo fileInfo(outputFileName);
		const auto      src = QString("%1/%2.%3").arg(QStandardPaths::writableLocation(QStandardPaths::TempLocation), QUuid::createUuid().toString(QUuid::WithoutBraces), fileInfo.suffix());
		ScopedCall      srcGuard([&] {
			QFile::remove(src);
		});
		{
			QFile file(src);
			if (!file.open(QIODevice::WriteOnly))
			{
				PLOGE << "Cannot write to " << src;
				return;
			}
			file.write(data);
		}
		const auto ext = getParameter(CONVERTER_EXT, fileInfo.suffix());
		const auto dst = QString("%1/%2.%3").arg(QStandardPaths::writableLocation(QStandardPaths::TempLocation), QUuid::createUuid().toString(QUuid::WithoutBraces), ext);
		ScopedCall dstGuard([&] {
			QFile::remove(dst);
		});

		auto arguments = getParameter(CONVERTER_ARGUMENTS, QString(R"("%1" "%2")").arg(src, dst));
		arguments.replace("%src%", src);
		arguments.replace("%dst%", dst);

		if (!Util::RunProcess(command, arguments, getParameter(CONVERTER_CWD), true))
			return;

		QFile file(dst);
		if (!file.open(QIODevice::ReadOnly))
		{
			PLOGE << "Cannot read from " << dst;
			return;
		}
		data = file.readAll();
		file.close();

		outputFileName = fileInfo.dir().filePath(QString("%1.%2").arg(fileInfo.completeBaseName(), ext));
	}
};

NoSqlRequester::NoSqlRequester(
	const std::shared_ptr<const Flibrary::ILogicFactory>& logicFactory,
	std::shared_ptr<ISettings>                            settings,
	std::shared_ptr<const Flibrary::ICollectionProvider>  collectionProvider,
	std::shared_ptr<const Flibrary::IBookExtractor>       bookExtractor,
	std::shared_ptr<const Flibrary::IDatabaseProvider>    databaseProvider,
	std::shared_ptr<const ICoverCache>                    coverCache,
	std::shared_ptr<Flibrary::IAnnotationController>      annotationController
)
	: m_impl { logicFactory, std::move(settings), std::move(collectionProvider), std::move(bookExtractor), std::move(databaseProvider), std::move(coverCache), std::move(annotationController) }
{
}

NoSqlRequester::~NoSqlRequester() = default;

QByteArray NoSqlRequester::GetCover(const QString& bookId) const
{
	return m_impl->GetCoverThumbnail(bookId);
}

QByteArray NoSqlRequester::GetCoverThumbnail(const QString& bookId) const
{
	return GetCover(bookId);
}

std::pair<QString, QByteArray> NoSqlRequester::GetBook(const QString& bookId, const bool restoreImages, const IRequester::Parameters& parameters) const
{
	auto [_, title, data] = m_impl->GetBook(bookId, restoreImages, parameters, Flibrary::ExportStat::Type::Read);
	return std::make_pair(title, std::move(data));
}

std::pair<QString, QByteArray> NoSqlRequester::GetBookForDownload(const QString& bookId, const bool restoreImages, const IRequester::Parameters& parameters) const
{
	auto [_, title, data] = m_impl->GetBook(bookId, restoreImages, parameters, Flibrary::ExportStat::Type::WebDownload);
	return std::make_pair(title, std::move(data));
}

std::pair<QString, QByteArray> NoSqlRequester::GetBookForDownloadZip(const QString& bookId, const bool restoreImages, const IRequester::Parameters& parameters) const
{
	auto [fileName, title, data] = m_impl->GetBook(bookId, restoreImages, parameters, Flibrary::ExportStat::Type::WebDownload);
	data                         = Compress(data, std::move(fileName));
	return std::make_pair(QFileInfo(title).fileName() + ".zip", std::move(data));
}

QString INoSqlRequester::GetProfileRoot(const ISettings& settings, const QString& profileTitle)
{
	if (profileTitle.isEmpty())
		return CONVERTER_ROOT;

	const auto group    = settings.CreateGroupSettings(CONVERTERS_ROOT);
	auto       profiles = group->GetGroups();
	const auto it       = std::ranges::find(profiles, profileTitle, [&](const QString& item) {
		const auto title = group->Get(QString("%1/%2").arg(item, CONVERTER_TITLE)).toString();
		return title;
	});

	return it != profiles.end() ? QString("%1/%2").arg(CONVERTERS_ROOT, *it) : CONVERTER_ROOT;
}
