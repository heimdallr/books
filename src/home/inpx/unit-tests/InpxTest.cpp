#include "inpx/inpx.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "database/interface/IFactory.h"

#include "interface/logic/IDatabaseProvider.h"

#include "database/factory/Factory.h"
#include "inpx/InpxConstant.h"

#include "zip.h"

namespace HomeCompa::Flibrary::Test {

using SetInpx      = std::function<void(IZipFileController&)>;
using Check        = std::function<void(const Inpx::UpdateResult&, DB::IDatabase&)>;
using ParseProcess = void (Inpx::Parser::*)(Inpx::Parser::IniMap data, Inpx::CreateCollectionMode mode, Inpx::Parser::Callback callback);

auto Process(const SetInpx& setInpx, const Check& check, const ParseProcess process, const QString& archiveFolder = "folder", Inpx::CreateCollectionMode createMode = Inpx::CreateCollectionMode::None)
{
	static constexpr auto dbPath = "file:my_shared_mem_db?mode=memory&cache=shared";
	auto                  db     = DB::Factory::Create<DB::IDatabaseWritable>(DB::IFactory::Impl::Sqlite, std::format(R"(path="{}")", dbPath));

	QByteArray bytes;
	{
		const auto zipFiles = Zip::CreateZipFileController();
		setInpx(*zipFiles);

		QBuffer zipStream(&bytes);
		zipStream.open(QIODevice::WriteOnly);
		Zip zip(zipStream, Zip::Format::Zip);
		zip.SetProperty(Zip::PropertyId::CompressionMethod, QVariant::fromValue(Zip::CompressionMethod::Copy));
		zip.SetProperty(Zip::PropertyId::CompressionLevel, QVariant::fromValue(Zip::CompressionLevel::None));
		zip.Write(*zipFiles);
	}

	QEventLoop           eventLoop;
	Inpx::Parser         parser;
	Inpx::Parser::IniMap ini {
		{                        DB_PATH,                                           dbPath },
		{               DB_CREATE_SCRIPT,                   ":/data/CreateCollection.json" },
		{               DB_UPDATE_SCRIPT,                   ":/data/UpdateCollection.json" },
		{                    GENRES_PATH,                             ":/data/genres.json" },
		{ SET_DATABASE_VERSION_STATEMENT, IDatabaseProvider::GetDatabaseVersionStatement() },
		{                      INPX_PATH,  QString::fromUtf8(bytes.toBase64()) + "_BASE64" },
		{                 ARCHIVE_FOLDER,                                    archiveFolder },
		{              ADDITIONAL_FOLDER,                           archiveFolder + "/etc" },
		{           DEFAULT_ARCHIVE_TYPE,                                             "7z" },
	};

	std::invoke(process, std::ref(parser), std::move(ini), createMode, [&](const Inpx::UpdateResult& result) {
		check(result, *db);
		eventLoop.exit();
	});

	eventLoop.exec();

	return DB::Factory::Create<DB::IDatabase>(DB::IFactory::Impl::Sqlite, std::format(R"(path="{}")", dbPath));
}

struct InpxTestData
{
	struct Check
	{
		QString                               query;
		std::vector<std::vector<std::string>> results;
	};

	std::vector<QString> files;
	std::vector<Check>   checks;
	Inpx::UpdateResult   result { .genres = 1 };

	std::vector<QString> updateFiles;
	std::vector<Check>   updateChecks;
	Inpx::UpdateResult   updateResult { .genres = 1 };
};

struct InpxTest : testing::TestWithParam<InpxTestData>
{
};

INSTANTIATE_TEST_SUITE_P(
	InpxTests,
	InpxTest,
	testing::Values(
		InpxTestData {
			// empty
			.files  = {                                             },
			.checks = { { "select count(42) from Books", { { "0" } } } },
},
		InpxTestData { // empty (no inp)
		               .files  = { ":/common/version.info" },
		               .checks = { { "select count(42) from Books", { { "0" } } } } },
		InpxTestData { // empty (no inp)
		               .files  = { ":/common/version.info", ":/common/version.info" },
		               .checks = { { "select count(42) from Books", { { "0" } } } } },
		InpxTestData { // one book
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		               .checks = { { "select count(42) from Books", { { "1" } } } },
		               .result = { .folders = 1, .authors = 1, .books = 1 } },
		InpxTestData { // one series
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0002/1.inp" },
		               .checks = { { "select count(42) from Books", { { "1" } } } },
		               .result = { .folders = 1, .authors = 1, .series = 1, .books = 1 } },
		InpxTestData { // multi series (2)
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0003/1.inp" },
		               .checks = { { "select count(42) from Books", { { "1" } } } },
		               .result = { .folders = 1, .authors = 1, .series = 2, .books = 1 } },
		InpxTestData { // author with nick
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0004/1.inp" },
		               .checks = {
						   { "select count(42) from Books", { { "2" } } },
						   { "select count(42) from Authors where NickName is not null", { { "1" } } },
					   },
		               .result = { .folders = 1, .authors = 1, .series = 1, .books = 2 } },
		InpxTestData { // usual parsing - inps, authors, books, series, etc
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/common/structure.info", ":/0005/1.inp", ":/0005/2.inp", ":/0005/3.inp", ":/0005/4.inp", ":/0005/5.inp" },
		               .checks = {
						   { "select count(42) from Books", { { "76" } } },
						   { "select count(42) from Authors", { { "122" } } },
						   { "select count(42) from Series", { { "46" } } },
						   { "select count(42) from Folders", { { "5" } } },
						   { "select NickName, count(42) from Authors group by NickName order by NickName",
						     {
								 { "", "121" },
								 { "gromoff", "1" },
							 } },
						   { "select nullif(LibRate, ''), count(42) from Books group by LibRate order by LibRate",
						     {
								 { "1", "7" },
								 { "2", "1" },
								 { "3", "4" },
								 { "4", "1" },
								 { "", "63" },
							 } },
						   { "select Lang, count(42) from Books group by Lang order by Lang",
						     {
								 { "en", "10" },
								 { "ru", "65" },
								 { "uk", "1" },
							 } },
						   { "select nullif(Year, ''), count(42) from Books group by Year order by Year",
						     {
								 { "", "11" },
								 { "1975", "1" },
								 { "2005", "2" },
								 { "2006", "2" },
								 { "2009", "1" },
								 { "2010", "2" },
								 { "2014", "1" },
								 { "2018", "3" },
								 { "2019", "3" },
								 { "2020", "2" },
								 { "2021", "3" },
								 { "2022", "4" },
								 { "2023", "8" },
								 { "2024", "6" },
								 { "2025", "7" },
								 { "2026", "20" },
							 } },
						   { "select nullif(Ext, ''), count(42) from Books group by Ext order by Ext",
						     {
								 { ".epub", "30" },
								 { ".fb2", "46" },
							 } },
						   { "select nullif(IsDeleted, ''), count(42) from Books group by IsDeleted order by IsDeleted",
						     {
								 { "0", "72" },
								 { "1", "4" },
							 } },
						   { "select nullif(SourceLib, ''), count(42) from Books group by SourceLib order by SourceLib",
						     {
								 { "flibusta", "48" },
								 { "librusec", "28" },
							 } },
					   },
		               .result = { .folders = 5, .authors = 122, .series = 46, .books = 76, .keywords = 60 } },
		InpxTestData { // update collection by author with nick
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0004/1.inp" },
		               .checks = {
						   { "select count(42) from Books", { { "2" } } },
						   { "select count(42) from Authors where NickName is not null", { { "1" } } },
					   },
		               .result = { .folders = 1, .authors = 1, .series = 1, .books = 2 },
		               .updateFiles={ ":/common/collection.info", ":/common/version.info", ":/0004/1.inp", ":/0006/6.inp" },
		               .updateChecks = {
						   { "select count(42) from Books", { { "3" } } },
						   { "select count(42) from Authors where NickName is not null", { { "1" } } },
					   },
		               .updateResult = { .folders = 1, .books = 1 } },
		InpxTestData { // update collection, old data update detected
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		               .checks = {
						   { "select count(42) from Books", { { "1" } } },
					   },
		               .result = { .folders = 1, .authors = 1, .books = 1 },
		               .updateFiles={ ":/common/collection.info", ":/common/version.info", ":/0002/1.inp", ":/0006/6.inp" },
		               .updateChecks = {
						   { "select count(42) from Books", { { "2" } } },
					   },
		               .updateResult = { .folders = 1, .authors = 1, .books = 1, .oldDataUpdateFound = true } },
		InpxTestData { // inpx.v2 :)
		               .files  = { ":/common/collection.info", ":/common/version.info", ":/0007/structure.info", ":/0007/1.inp" },
		               .checks = { { "select count(42) from Books", { { "1" } } } },
		               .result = { .folders = 1, .authors = 1, .series = 1, .books = 1, .keywords = 1 } }
	)
);

auto GetInpxSetter(const std::vector<QString>& files)
{
	return [&](IZipFileController& zipFiles) {
		for (const auto& file : files)
		{
			QFile stream(file);
			ASSERT_TRUE(stream.open(QIODevice::ReadOnly));
			zipFiles.AddFile(QFileInfo(file).fileName(), stream.readAll());
		}
	};
}

auto GetResultChecker(const std::vector<InpxTestData::Check>& checks, const Inpx::UpdateResult& updateResult)
{
	return [&](const Inpx::UpdateResult& result, DB::IDatabase& db) {
		EXPECT_EQ(result.error, updateResult.error);
		auto resultGenreFixed = result;
		if (!result.error)
			resultGenreFixed.genres = updateResult.genres;
		EXPECT_EQ(resultGenreFixed, updateResult);

		for (const auto& [queryText, results] : checks)
		{
			const auto query = db.CreateQuery(queryText);
			if (results.empty())
			{
				query->Execute();
				EXPECT_TRUE(query->Eof());
				continue;
			}

			size_t n = 0;
			for (const auto [r, q] : std::views::zip(results, *query))
			{
				++n;
				for (auto&& [value, index] : std::views::zip(r, std::views::iota(0)))
				{
					if (value.empty())
					{
						EXPECT_TRUE(query->IsNull(static_cast<size_t>(index)));
					}
					else
					{
						const auto queryValue = query->Get<const char*>(static_cast<size_t>(index));
						EXPECT_STREQ(queryValue, value.data());
					}
				}
			}
			EXPECT_EQ(n, results.size());
		}
	};
}

void CreateBadArchive(const QTemporaryDir& dir, const QString& fileName)
{
	QFile f(dir.filePath(fileName));
	ASSERT_TRUE(f.open(QIODevice::WriteOnly));
	f.write("12345");
}

TEST_P(InpxTest, Create)
{
	const auto& [files, checks, result, updateFiles, updateChecks, updateResult] = GetParam();

	const auto db = Process(GetInpxSetter(files), GetResultChecker(checks, result), &Inpx::Parser::CreateNewCollection);
	if (!updateFiles.empty())
		Process(GetInpxSetter(updateFiles), GetResultChecker(updateChecks, updateResult), &Inpx::Parser::UpdateCollection);
}

TEST(InpxTest, SkipLostBooksNoArchives)
{
	const InpxTestData testData {
		.files = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" }
	};

	const QTemporaryDir temporaryDir;

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::SkipLostBooks);
}

TEST(InpxTest, SkipLostBooksBadArchive)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		.result = { .badFolders = { "1.zip" } }
	};

	const QTemporaryDir temporaryDir;
	CreateBadArchive(temporaryDir, "1.zip");

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::SkipLostBooks);
}

TEST(InpxTest, BadArchive)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		.result = { .folders = 1, .authors = 1, .books = 1, .badFolders = { "1.zip" } }
	};

	const QTemporaryDir temporaryDir;
	CreateBadArchive(temporaryDir, "1.zip");

	const auto db = Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path());
}

TEST(InpxTest, BadUnIndexedFolder)
{
	const InpxTestData testData {
		.files = { ":/common/collection.info", ":/common/version.info" },
	};

	const QTemporaryDir temporaryDir;
	CreateBadArchive(temporaryDir, "1.zip");

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::ScanUnIndexedFolders);
}

TEST(InpxTest, UnIndexedFolderFb2)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info" },
		.result = { .folders = 1, .authors = 1, .books = 1 }
	};

	const QTemporaryDir temporaryDir;
	{
		QFile inp(":/0008/1.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(temporaryDir.filePath("1.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::ScanUnIndexedFolders);
}

TEST(InpxTest, UnIndexedFolderFbdOnly)
{
	const InpxTestData testData {
		.files = { ":/common/collection.info", ":/common/version.info" },
	};

	const QTemporaryDir temporaryDir;
	{
		QFile inp(":/0008/2.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(temporaryDir.filePath("1.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::ScanUnIndexedFolders);
}

TEST(InpxTest, UnIndexedFolderFbd)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info" },
		.result = { .folders = 1, .authors = 1, .books = 1 }
	};

	const QTemporaryDir temporaryDir;
	{
		QFile inp(":/0008/3.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(temporaryDir.filePath("1.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::ScanUnIndexedFolders);
}

TEST(InpxTest, UnIndexedFolderFbdZip)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info" },
		.result = { .folders = 1, .authors = 1, .books = 1 }
	};

	const QTemporaryDir temporaryDir;
	{
		QFile inp(":/0008/4.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(temporaryDir.filePath("1.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::ScanUnIndexedFolders);
}

/* @todo
TEST(InpxTest, UnIndexedFolderEpub)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info" },
		.result = { .folders = 1, .authors = 1, .books = 1 }
	};

	const QTemporaryDir temporaryDir;
	{
		QFile inp(":/0008/5.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(temporaryDir.filePath("1.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::ScanUnIndexedFolders);
}
*/

TEST(InpxTest, UnIndexedFiles)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		.result = {               .folders = 1,            .authors = 2,     .books = 2 }
	};

	const QTemporaryDir temporaryDir;
	{
		QFile inp(":/0009/1.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(temporaryDir.filePath("1.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::AddUnIndexedFiles);
}

TEST(InpxTest, ParseAnnotation)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		.checks = { { "select Text from Annotations order by rowid", { { "<p>Long annotation text with tag</p>" } } } },
		.result = { .folders = 1, .authors = 1, .books = 1 },
	};

	const QTemporaryDir temporaryDir;
	QDir                additional(temporaryDir.filePath("etc"));
	ASSERT_TRUE(additional.mkpath("."));
	{
		QFile inp(":/0010/annotations.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(additional.filePath("annotations.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::LoadAnnotations);
}

TEST(InpxTest, ParseAnnotationOld)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		.checks = { { "select Text from Annotations order by rowid", { { "<p>Old format annotation text</p>" } } } },
		.result = { .folders = 1, .authors = 1, .books = 1 },
	};

	const QTemporaryDir temporaryDir;
	QDir                additional(temporaryDir.filePath("etc"));
	ASSERT_TRUE(additional.mkpath("."));
	{
		QFile inp(":/0010/annotations.zip");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(additional.filePath("annotations.zip"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db =
		Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path(), Inpx::CreateCollectionMode::LoadAnnotations);
}

TEST(InpxTest, ParseReviews)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0001/1.inp" },
		.checks = { { "select Folder from Reviews order by rowid", { { "197401.7z" } } } },
		.result = { .folders = 1, .authors = 1, .books = 1 },
	};

	const QTemporaryDir temporaryDir;
	QDir                additional(temporaryDir.filePath("etc/reviews"));
	ASSERT_TRUE(additional.mkpath("."));
	{
		QFile inp(":/0011/197401.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(additional.filePath("197401.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db = Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path());
}

TEST(InpxTest, ParseCompilations)
{
	const InpxTestData testData {
		.files  = { ":/common/collection.info", ":/common/version.info", ":/0004/1.inp" },
		.checks = { { "select count(42) from Compilations", { { "1" } } }, { "select count(42) from Compilation_List", { { "1" } } }, },
		.result = { .folders = 1, .authors = 1, .series = 1, .books = 2 },
	};

	const QTemporaryDir temporaryDir;
	QDir                additional(temporaryDir.filePath("etc"));
	ASSERT_TRUE(additional.mkpath("."));
	{
		QFile inp(":/0012/compilations.7z");
		ASSERT_TRUE(inp.open(QIODevice::ReadOnly));
		QFile outp(additional.filePath("compilations.7z"));
		ASSERT_TRUE(outp.open(QIODevice::WriteOnly));
		EXPECT_EQ(outp.write(inp.readAll()), inp.size());
	}

	const auto db = Process(GetInpxSetter(testData.files), GetResultChecker(testData.checks, testData.result), &Inpx::Parser::CreateNewCollection, temporaryDir.path());
}

} // namespace HomeCompa::Flibrary::Test
