#pragma once

#include <memory>

#include <QList>
#include <QModelIndex>
#include <QString>

#include "fnd/Lockable.h"

#include "interface/constants/Enums.h"

#include "network/rest/connection/IConnection.h"
#include "util/BookUtil.h"
#include "util/executor/factory.h"

#include "zip.h"

#include "export/flint.h"

class QAbstractItemModel;
class QTemporaryDir;

namespace HomeCompa {

class ISettings;

}

namespace HomeCompa::RestAPI {

struct IConnection;

}

namespace HomeCompa::DB {

class IDatabase;

}

namespace HomeCompa::Util {

class IBookHasher;
class IExecutor;

}

namespace HomeCompa::DB::Factory {

enum class Impl;

}

namespace HomeCompa::Flibrary {

class ILogicFactory : public Lockable<ILogicFactory> // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	class ITemporaryDir // NOLINT(cppcoreguidelines-special-member-functions)
	{
	public:
		virtual ~ITemporaryDir()                                = default;
		virtual QString filePath(const QString& fileName) const = 0;
		virtual QString path() const                            = 0;
	};

public:
	virtual ~ILogicFactory() = default;

public:
	[[nodiscard]] virtual std::shared_ptr<class ITreeViewController>       GetTreeViewController(ItemType type) const                                                                                 = 0;
	[[nodiscard]] virtual std::shared_ptr<class ArchiveParser>             CreateArchiveParser() const                                                                                                = 0;
	[[nodiscard]] virtual std::unique_ptr<Util::IExecutor>                 GetExecutor(Util::ExecutorInitializer initializer = {}) const                                                              = 0;
	[[nodiscard]] virtual std::shared_ptr<class IGroupController>          CreateGroupController() const                                                                                              = 0;
	[[nodiscard]] virtual std::shared_ptr<class IBookSearchController>     CreateSearchController() const                                                                                             = 0;
	[[nodiscard]] virtual std::shared_ptr<class IBooksContextMenuProvider> CreateBooksContextMenuProvider() const                                                                                     = 0;
	[[nodiscard]] virtual std::shared_ptr<class IUserDataController>       CreateUserDataController() const                                                                                           = 0;
	[[nodiscard]] virtual std::shared_ptr<class IBooksExtractor>           CreateBooksExtractor() const                                                                                               = 0;
	[[nodiscard]] virtual std::shared_ptr<class IInpxGenerator>            CreateInpxGenerator() const                                                                                                = 0;
	[[nodiscard]] virtual std::shared_ptr<class IUpdateChecker>            CreateUpdateChecker() const                                                                                                = 0;
	[[nodiscard]] virtual std::shared_ptr<class ICollectionCleaner>        CreateCollectionCleaner() const                                                                                            = 0;
	[[nodiscard]] virtual std::shared_ptr<class IOpdsController>           CreateOpdsController() const                                                                                               = 0;
	[[nodiscard]] virtual std::shared_ptr<class IFillTemplateConverter>    CreateFillTemplateConverter(bool needStub = false) const                                                                   = 0;
	[[nodiscard]] virtual std::shared_ptr<const Util::IBookHasher>         CreateBookHasher() const                                                                                                   = 0;
	[[nodiscard]] virtual std::shared_ptr<ISettings>                       CreateSettingsStub() const                                                                                                 = 0;
	[[nodiscard]] virtual std::shared_ptr<ISettings>                       CreateSettingsDecorator(std::shared_ptr<ISettings> settings, std::unordered_map<QString, QVariant> replacement = {}) const = 0;
	[[nodiscard]] virtual std::shared_ptr<Zip::ProgressCallback>           CreateZipProgressCallback(std::shared_ptr<class IProgressController> progressController) const                             = 0;
	[[nodiscard]] virtual std::shared_ptr<ITemporaryDir>                   CreateTemporaryDir(bool singleInstance = false) const                                                                      = 0;
	[[nodiscard]] virtual std::shared_ptr<ITemporaryDir>                   CreateTemporaryDir(const QString& path) const                                                                              = 0;
	[[nodiscard]] virtual std::unique_ptr<RestAPI::IConnection>            CreateRestAPIConnection(std::string address, RestAPI::IConnection::Headers headers = {}) const                             = 0;
	[[nodiscard]] virtual Util::ExtractedBooks                             GetExtractedBooks(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList = {}) const     = 0;
	[[nodiscard]] virtual Util::ExtractedBook                              GetCurrentExtractedBook() const                                                                                            = 0;

	virtual bool StartDetachedProcess(const QString& process, const QStringList& args) const                                                                = 0;
	virtual bool StartReader(const QString& process, const QString& fileName, std::shared_ptr<ITemporaryDir> temporaryDir, QObject* parent = nullptr) const = 0;

	virtual void FindBook(NavigationMode navigationMode, const QString& navigationId = {}, long long bookId = -1) const = 0;

public: // special
	[[nodiscard]] virtual std::shared_ptr<IProgressController> GetProgressController() const = 0;

	FLINT_EXPORT static std::vector<std::vector<QString>> GetSelectedBookIds(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList, const std::vector<int>& roles);
	FLINT_EXPORT static void                              FillScriptTemplate(DB::IDatabase& db, QString& scriptTemplate, const Util::ExtractedBook& book);
};

} // namespace HomeCompa::Flibrary
