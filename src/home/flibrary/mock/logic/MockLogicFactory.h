#pragma once

#include <gmock/gmock.h>

#include "interface/logic/ILogicFactory.h"

#include "util/IExecutor.h"

namespace HomeCompa::Flibrary::Test {

class MockTemporaryDir : public ILogicFactory::ITemporaryDir
{
public: // ILogicFactory::ITemporaryDir
	MOCK_METHOD(QString, filePath, (const QString& fileName), (const, override));
	MOCK_METHOD(QString, path, (), (const, override));
};

class MockLogicFactory : public ILogicFactory
{
	using QStringMap = std::unordered_map<QString, QVariant>;

public:
	MOCK_METHOD(std::shared_ptr<class ITreeViewController>, GetTreeViewController, (ItemType type), (const, override));
	MOCK_METHOD(std::shared_ptr<class ArchiveParser>, CreateArchiveParser, (), (const, override));
	MOCK_METHOD(std::unique_ptr<Util::IExecutor>, GetExecutor, (Util::ExecutorInitializer initializer), (const, override));
	MOCK_METHOD(std::shared_ptr<class IGroupController>, CreateGroupController, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IBookSearchController>, CreateSearchController, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IBooksContextMenuProvider>, CreateBooksContextMenuProvider, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IUserDataController>, CreateUserDataController, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IBooksExtractor>, CreateBooksExtractor, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IInpxGenerator>, CreateInpxGenerator, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IUpdateChecker>, CreateUpdateChecker, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class ICollectionCleaner>, CreateCollectionCleaner, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IOpdsController>, CreateOpdsController, (), (const, override));
	MOCK_METHOD(std::shared_ptr<class IFillTemplateConverter>, CreateFillTemplateConverter, (bool needStub), (const, override));
	MOCK_METHOD(std::shared_ptr<const Util::IBookHasher>, CreateBookHasher, (), (const, override));
	MOCK_METHOD(std::shared_ptr<ISettings>, CreateSettingsStub, (), (const, override));
	MOCK_METHOD(std::shared_ptr<ISettings>, CreateSettingsDecorator, (std::shared_ptr<ISettings> settings, QStringMap replacement), (const, override));
	MOCK_METHOD(std::shared_ptr<Zip::ProgressCallback>, CreateZipProgressCallback, (std::shared_ptr<class IProgressController> progressController), (const, override));
	MOCK_METHOD(std::shared_ptr<ITemporaryDir>, CreateTemporaryDir, (bool singleInstance), (const, override));
	MOCK_METHOD(std::shared_ptr<ITemporaryDir>, CreateTemporaryDir, (const QString& path), (const, override));
	MOCK_METHOD(std::unique_ptr<RestAPI::IConnection>, CreateRestAPIConnection, (std::string address, RestAPI::IConnection::Headers headers), (const, override));
	MOCK_METHOD(Util::ExtractedBooks, GetExtractedBooks, (QAbstractItemModel * model, const QModelIndex& index, const QList<QModelIndex>& indexList), (const, override));
	MOCK_METHOD(Util::ExtractedBook, GetCurrentExtractedBook, (), (const, override));
	MOCK_METHOD(void, FindBook, (NavigationMode navigationMode, const QString& navigationId, long long bookId), (const, override));
	MOCK_METHOD(std::shared_ptr<IProgressController>, GetProgressController, (), (const, override));
	MOCK_METHOD(bool, StartReader, (const QString& process, const QString& fileName, std::shared_ptr<ITemporaryDir> temporaryDir, QObject* parent), (const, override));
	MOCK_METHOD(bool, StartDetachedProcess, (const QString& process, const QStringList& args), (const, override));
};

static_assert(!std::is_abstract_v<MockTemporaryDir>, "MockTemporaryDir is abstract!");
static_assert(!std::is_abstract_v<MockLogicFactory>, "MockLogicFactory is abstract!");

} // namespace HomeCompa::Flibrary::Test
