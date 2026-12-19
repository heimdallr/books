#pragma once

#include <memory>

#include "fnd/NonCopyMovable.h"

#include "interface/logic/ILogicFactory.h"

namespace Hypodermic {

class Container;

}

namespace HomeCompa::Flibrary {

class LogicFactory final : public ILogicFactory
{
	NON_COPY_MOVABLE(LogicFactory)

public:
	explicit LogicFactory(Hypodermic::Container& container);
	~LogicFactory() override;

private: // ILogicFactory
	[[nodiscard]] std::shared_ptr<ITreeViewController>       GetTreeViewController(ItemType type) const override;
	[[nodiscard]] std::shared_ptr<ArchiveParser>             CreateArchiveParser() const override;
	[[nodiscard]] std::unique_ptr<Util::IExecutor>           GetExecutor(Util::ExecutorInitializer initializer) const override;
	[[nodiscard]] std::shared_ptr<IGroupController>          CreateGroupController() const override;
	[[nodiscard]] std::shared_ptr<IBookSearchController>     CreateSearchController() const override;
	[[nodiscard]] std::shared_ptr<IBooksContextMenuProvider> CreateBooksContextMenuProvider() const override;
	[[nodiscard]] std::shared_ptr<IUserDataController>       CreateUserDataController() const override;
	[[nodiscard]] std::shared_ptr<IBooksExtractor>           CreateBooksExtractor() const override;
	[[nodiscard]] std::shared_ptr<IInpxGenerator>            CreateInpxGenerator() const override;
	[[nodiscard]] std::shared_ptr<IUpdateChecker>            CreateUpdateChecker() const override;
	[[nodiscard]] std::shared_ptr<ICollectionCleaner>        CreateCollectionCleaner() const override;
	[[nodiscard]] std::shared_ptr<IOpdsController>           CreateOpdsController() const override;
	[[nodiscard]] std::shared_ptr<IFillTemplateConverter>    CreateFillTemplateConverter(bool needStub) const override;
	[[nodiscard]] std::shared_ptr<const Util::IBookHasher>   CreateBookHasher() const override;
	[[nodiscard]] std::shared_ptr<ISettings>                 CreateSettingsStub() const override;
	[[nodiscard]] std::shared_ptr<ISettings>                 CreateSettingsDecorator(std::shared_ptr<ISettings> settings, std::unordered_map<QString, QVariant> replacement) const override;
	[[nodiscard]] std::shared_ptr<Zip::ProgressCallback>     CreateZipProgressCallback(std::shared_ptr<IProgressController> progressController) const override;
	[[nodiscard]] std::shared_ptr<ITemporaryDir>             CreateTemporaryDir(bool singleInstance) const override;
	[[nodiscard]] std::shared_ptr<ITemporaryDir>             CreateTemporaryDir(const QString& path) const override;
	[[nodiscard]] std::unique_ptr<RestAPI::IConnection>      CreateRestAPIConnection(std::string address, RestAPI::IConnection::Headers headers) const override;
	[[nodiscard]] Util::ExtractedBooks                       GetExtractedBooks(QAbstractItemModel* model, const QModelIndex& index, const QList<QModelIndex>& indexList) const override;
	[[nodiscard]] Util::ExtractedBook                        GetCurrentExtractedBook() const override;

	bool StartDetachedProcess(const QString& process, const QStringList& args) const override;
	bool StartReader(const QString& process, const QString& fileName, std::shared_ptr<ITemporaryDir> temporaryDir, QObject* parent) const override;

	void FindBook(NavigationMode navigationMode, const QString& navigationId, long long bookId) const override;

public: // special
	[[nodiscard]] std::shared_ptr<IProgressController> GetProgressController() const override;

private:
	struct Impl;
	std::unique_ptr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
