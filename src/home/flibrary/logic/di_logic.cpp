#include "di_logic.h"

#include <QCoreApplication>

#include "fnd/Settings.h"

#include "interface/constants/SettingsConstant.h"

#include "Annotation/AnnotationController.h"
#include "Annotation/AuthorAnnotationController.h"
#include "ChangeNavigationController/GroupController.h"
#include "ChangeNavigationController/SearchController.h"
#include "Collection/CollectionAutoUpdater.h"
#include "Collection/CollectionCleaner.h"
#include "Collection/CollectionController.h"
#include "Collection/CollectionProvider.h"
#include "Collection/CollectionUpdateChecker.h"
#include "Hypodermic/Hypodermic.h"
#include "data/DataItemFactory.h"
#include "data/DataProvider.h"
#include "data/ModelProvider.h"
#include "data/NavigationQueryExecutor.h"
#include "database/DatabaseMigrator.h"
#include "database/DatabaseProvider.h"
#include "database/factory/Factory.h"
#include "extract/BookExtractor.h"
#include "extract/BooksExtractor.h"
#include "joke/factory/JokeRequesterFactory.h"
#include "log/LogController.h"
#include "model/FilteredProxyModel.h"
#include "model/GenreModel.h"
#include "model/LanguageModel.h"
#include "model/ListModel.h"
#include "model/LogModel.h"
#include "model/SortFilterProxyModel.h"
#include "model/TreeModel.h"
#include "network/network/downloader.h"
#include "platform/PlatformUtil.h"
#include "script/CommandExecutor.h"
#include "script/ScriptController.h"
#include "shared/BookInteractor.h"
#include "shared/BooksContextMenuProvider.h"
#include "shared/CommandLine.h"
#include "shared/DesktopServices.h"
#include "shared/FileSystemController.h"
#include "shared/FilterController.h"
#include "shared/ImageViewerController.h"
#include "shared/LibRateProvider.h"
#include "shared/MenuCustomizer.h"
#include "shared/NavigationUndoRedo.h"
#include "shared/OpdsController.h"
#include "shared/ProgressController.h"
#include "shared/ReaderController.h"
#include "shared/RecentOpenBookController.h"
#include "shared/SingleInstanceController.h"
#include "shared/TaskQueue.h"
#include "shared/UpdateChecker.h"
#include "shared/ZipFactory.h"
#include "userdata/UserDataController.h"
#include "util/ImageRestore.h"
#include "util/app.h"
#include "util/bookhash/flihash.h"

#include "LogicFactory.h"

#include "config/version.h"

namespace HomeCompa::Flibrary {

void DiLogic(Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container)
{
	builder.registerType<DB::DatabaseFactory>().as<DB::IFactory>();

	builder.registerType<BooksContextMenuProvider>().as<IBooksContextMenuProvider>();
	builder.registerType<BooksExtractor>().as<IBooksExtractor>();
	builder.registerType<CollectionAutoUpdater>().as<ICollectionAutoUpdater>();
	builder.registerType<CollectionCleanerLogic>().as<ICollectionCleaner>();
	builder.registerType<CollectionUpdateChecker>().as<ICollectionUpdateChecker>();
	builder.registerType<CommandLine>().as<ICommandLine>();
	builder.registerType<DatabaseMigrator>().as<IDatabaseMigrator>();
	builder.registerType<DataItemFactory>().as<IDataItemFactory>();
	builder.registerType<DesktopServices>().as<IDesktopServices>();
	builder.registerType<FilteredProxyModel>().as<AbstractFilteredProxyModel>();
	builder.registerType<FileSystemController>().as<IFileSystemController>();
	builder.registerType<GenreModel>().as<IGenreModel>();
	builder.registerType<GroupController>().as<IGroupController>();
	builder.registerType<ImageViewerController>().as<IImageViewerController>();
	builder.registerType<LanguageModel>().as<ILanguageModel>();
	builder.registerType<ListModel>().as<AbstractListModel>();
	builder.registerType<LogModel>().as<ILogModel>();
	builder.registerType<OpdsController>().as<IOpdsController>();
	builder.registerType<ProgressController>().as<IProgressController>();
	builder.registerType<RecentOpenBookController>().as<IRecentOpenBookController>();
	builder.registerType<ScriptController>().as<IScriptController>();
	builder.registerType<SingleInstanceController>().as<ISingleInstanceController>();
	builder.registerType<SortFilterProxyModel>().as<AbstractSortFilterProxyModel>();
	builder.registerType<TreeModel>().as<AbstractTreeModel>();
	builder.registerType<UpdateChecker>().as<IUpdateChecker>();
	builder.registerType<UserDataController>().as<IUserDataController>();
	builder.registerType<ZipFactory>().as<IZipFactory>();

	builder.registerType<Platform::PlatformUtilProvider>().as<Platform::IPlatformUtilProvider>();
	builder.registerType<Util::ImageRestorer>().as<Util::IImageRestorer>();

	builder.registerType<AnnotationController>().as<IAnnotationController>().singleInstance();
	builder.registerType<AuthorAnnotationController>().as<IAuthorAnnotationController>().singleInstance();
	builder.registerType<BookExtractor>().as<IBookExtractor>().singleInstance();
	builder.registerType<BookInteractor>().as<IBookInteractor>().singleInstance();
	builder.registerType<CollectionController>().as<ICollectionController>().singleInstance();
	builder.registerType<CollectionProvider>().as<ICollectionProvider>().singleInstance();
	builder.registerType<CommandExecutor>().as<IScriptController::ICommandExecutor>().singleInstance();
	builder.registerType<DatabaseProvider>().as<IDatabaseController>().singleInstance();
	builder.registerType<DataProvider>().as<IDataProvider>().singleInstance();
	builder.registerType<DataProvider>().as<IFilterDataProvider>().singleInstance();
	builder.registerType<FilterController>().as<IFilterController>().singleInstance();
	builder.registerType<MenuCustomizer>().as<IMenuCustomizer>().singleInstance();
	builder.registerType<LogController>().as<ILogController>().singleInstance();
	builder.registerType<NavigationQueryExecutor>().as<INavigationQueryExecutor>().singleInstance();
	builder.registerType<NavigationUndoRedo>().as<INavigationUndoRedo>().singleInstance();
	builder.registerType<ProgressController>().as<IMainProgressController>().singleInstance();
	builder.registerType<ReaderController>().as<IReaderController>().singleInstance();
	builder.registerType<SearchController>().as<IBookSearchController>().singleInstance();

	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::shared_ptr { Network::AbstractDownloader::Create() };
		})
		.as<Network::IDownloader>();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::shared_ptr { Util::AbstractApplication::Create() };
		})
		.as<Util::IApplication>();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::shared_ptr { Util::CreateBookHasher() };
		})
		.as<Util::IBookHasher>();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			return ctx.resolve<IDatabaseController>();
		})
		.as<IDatabaseProvider>();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			return ctx.resolve<IDataProvider>();
		})
		.as<IBookInfoProvider>();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			return ctx.resolve<IDataProvider>();
		})
		.as<INavigationInfoProvider>();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			return ctx.resolve<IFilterController>();
		})
		.as<IFilterProvider>();

	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return JokeRequesterFactory::Create(*container);
		})
		.as<IJokeRequesterFactory>()
		.singleInstance();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::make_shared<LogicFactory>(*container);
		})
		.as<ILogicFactory>()
		.singleInstance();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::make_shared<ModelProvider>(*container);
		})
		.as<IModelProvider>()
		.singleInstance();
	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext&) {
			return std::make_shared<ScriptControllerProvider>(*container);
		})
		.as<IScriptControllerProvider>()
		.singleInstance();

	builder
		.registerInstanceFactory([&](Hypodermic::ComponentContext& ctx) {
			const auto settings = ctx.resolve<ISettings>();
			return settings->Get(Constant::Settings::PREFER_LIBRATE_VIEW_PRECISION_KEY, Constant::Settings::LIBRATE_VIEW_PRECISION_DEFAULT) <= Constant::Settings::LIBRATE_VIEW_PRECISION_DEFAULT
			         ? std::shared_ptr<AbstractLibRateProvider> { ctx.resolve<LibRateProviderSimple>() }
			         : std::shared_ptr<AbstractLibRateProvider> { ctx.resolve<LibRateProviderDouble>() };
		})
		.as<ILibRateProvider>()
		.singleInstance();

	builder
		.registerInstanceFactory([](Hypodermic::ComponentContext&) {
			static auto taskQueue = std::make_shared<TaskQueue>();
			return taskQueue;
		})
		.as<ITaskQueue>();

	builder
		.registerInstanceFactory([](Hypodermic::ComponentContext& ctx) -> std::shared_ptr<SettingsFactory::AbstractSettings> {
			const auto installerInfoProvider = ctx.resolve<Util::IApplication>();
			return installerInfoProvider->GetInstallerDescription().type == Util::InstallerType::portable
			         ? SettingsFactory::Create(QString("%1/%2.ini").arg(QCoreApplication::applicationDirPath()).arg(PRODUCT_ID))
			         : SettingsFactory::Create(COMPANY_ID, PRODUCT_ID);
		})
		.as<ISettings>()
		.singleInstance();
}

} // namespace HomeCompa::Flibrary
