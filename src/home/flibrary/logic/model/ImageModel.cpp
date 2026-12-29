#include "ImageModel.h"

#include <QFileInfo>
#include <QImage>
#include <QSortFilterProxyModel>
#include <QTimer>

#include "fnd/ScopedCall.h"
#include "fnd/UiTimer.h"
#include "fnd/try.h"

#include "interface/constants/ImageModelRole.h"
#include "interface/constants/ModelRole.h"
#include "interface/localization.h"

#include "data/DataItem.h"
#include "util/FunctorExecutionForwarder.h"
#include "util/ImageUtil.h"
#include "util/executor/ThreadPool.h"

#include "Constant.h"
#include "QtTypes.h"
#include "zip.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

constexpr auto CONTEXT = "ImageModel";
constexpr auto COVER   = QT_TRANSLATE_NOOP("ImageModel", "Cover");
constexpr auto IMAGE   = QT_TRANSLATE_NOOP("ImageModel", "Image #%1");

TR_DEF

struct ExtractItem
{
	int            zipId { -1 };
	QString        fileName;
	IDataItem::Ptr book;
	bool           isCover { false };
	int            ordNum { -1 };
	QImage         image;
	QImage         fullImage;
};

using ExtractItems = std::vector<ExtractItem>;

class Extractor
{
	NON_COPY_MOVABLE(Extractor)

public:
	class IObserver // NOLINT(cppcoreguidelines-special-member-functions)
	{
	public:
		virtual ~IObserver() = default;

		virtual void OnItemsCreated(ExtractItems items)                    = 0;
		virtual void OnExtractThumbnailFinished(int row, QByteArray bytes) = 0;
		virtual void OnExtractViewImageFinished(int row, QByteArray bytes) = 0;
		virtual void OnExtractSaveFinished(int row, QByteArray bytes)      = 0;
	};

public:
	Extractor(int n, QString filePath, IDataItem::Items books, IObserver& observer, std::shared_ptr<const IZipFactory> zipFactory)
		: m_observer { observer }
	{
		m_threadPool.enqueue([this, n, filePath = std::move(filePath), books = std::move(books), zipFactory = std::move(zipFactory)](size_t&, const std::stop_token& stop) mutable {
			if (books.empty() || stop.stop_requested())
				return;

			std::unordered_map<QString, IDataItem::Ptr> bookFiles;
			for (auto&& book : books)
			{
				auto fileName = QFileInfo(book->GetRawData(BookItem::Column::FileName)).completeBaseName();
				bookFiles.try_emplace(std::move(fileName), std::move(book));
			}

			if (stop.stop_requested())
				return;

			m_zip = zipFactory->ReadFile(filePath);

			if (!m_zip || stop.stop_requested())
				return;

			ExtractItems items;

			for (auto&& fileName : m_zip->GetFileNameList())
			{
				const auto split = fileName.split('/', Qt::SkipEmptyParts);
				if (const auto it = bookFiles.find(split.front()); it != bookFiles.end())
				{
					if (auto& item = items.emplace_back(n, std::move(fileName), it->second, split.size() == 1); !item.isCover)
						item.ordNum = split.back().toInt();
				}
				if (stop.stop_requested())
					return;
			}

			if (stop.stop_requested())
				return;

			std::ranges::sort(items, {}, [](const ExtractItem& item) {
				return std::tuple<const QString&, const QString, const QString, int>(
					item.book->GetRawData(BookItem::Column::AuthorFull),
					item.book->GetRawData(BookItem::Column::Title),
					item.book->GetId(),
					item.ordNum
				);
			});

			m_observer.OnItemsCreated(std::move(items));
		});
	}

	~Extractor()
	{
		m_threadPool.wait();
	}

	void ExtractImage(const int row, QString fileName)
	{
		Enqueue(row, std::move(fileName), &IObserver::OnExtractThumbnailFinished);
	}

	void RequestImage(const int row, QString fileName)
	{
		Enqueue(row, std::move(fileName), &IObserver::OnExtractViewImageFinished);
	}

	void SaveImage(const int row, QString fileName)
	{
		Enqueue(row, std::move(fileName), &IObserver::OnExtractSaveFinished);
	}

private:
	void Enqueue(const int row, QString fileName, void (IObserver::*onFinished)(int, QByteArray))
	{
		if (!m_zip)
			return;

		m_threadPool.enqueue([this, row, fileName = std::move(fileName), onFinished](size_t&, const std::stop_token&) {
			auto bytes = m_zip->Read(fileName)->GetStream().readAll();
			std::invoke(onFinished, std::ref(m_observer), row, std::move(bytes));
		});
	}

private:
	IObserver&                  m_observer;
	std::unique_ptr<const IZip> m_zip;
	Util::ThreadPool<>          m_threadPool { Util::ThreadPool<>::Initializer { .threadCount = 1 } };
};

class Decoder
{
	NON_COPY_MOVABLE(Decoder)

	static unsigned int GetThreadCount()
	{
		const auto threadCount = std::thread::hardware_concurrency();
		return threadCount > 4 ? threadCount - 4 : 1;
	}

public:
	class IObserver // NOLINT(cppcoreguidelines-special-member-functions)
	{
	public:
		virtual ~IObserver() = default;

		virtual void OnDecodeThumbnailFinished(int row, QImage image) = 0;
		virtual void OnDecodeViewFinished(int row, QImage image)      = 0;
		virtual void OnDecodeSaveFinished(int row, QImage image)      = 0;
	};

public:
	Decoder(const int imageSize, IObserver& observer)
		: m_imageSize { imageSize }
		, m_observer { observer }
	{
	}

	~Decoder()
	{
		m_threadPool.wait();
	}

	void DecodeThumbnail(const int row, QByteArray bytes)
	{
		Enqueue(row, std::move(bytes), true, &IObserver::OnDecodeThumbnailFinished);
	}

	void DecodeView(const int row, QByteArray bytes)
	{
		Enqueue(row, std::move(bytes), false, &IObserver::OnDecodeViewFinished);
	}

	void DecodeSave(const int row, QByteArray bytes)
	{
		Enqueue(row, std::move(bytes), false, &IObserver::OnDecodeSaveFinished);
	}

private:
	void Enqueue(const int row, QByteArray bytes, const bool needScale, void (IObserver::*invoker)(int, QImage))
	{
		m_threadPool.enqueue(
			[this, row, needScale, invoker, bytes = std::move(bytes)](size_t&, const std::stop_token&) {
				auto image = Util::Decode(bytes);
				if (!image.isNull())
					if (needScale && std::max(image.width(), image.height()) > m_imageSize)
						image = image.scaled(m_imageSize, m_imageSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);

				std::invoke(invoker, std::ref(m_observer), row, std::move(image));
			},
			!needScale
		);
	}

private:
	const int          m_imageSize;
	IObserver&         m_observer;
	Util::ThreadPool<> m_threadPool { Util::ThreadPool<>::Initializer { .threadCount = GetThreadCount() } };
};

class Model final
    : public QAbstractListModel
    , public Extractor::IObserver
    , public Decoder::IObserver
{
public:
	static std::unique_ptr<QAbstractItemModel> Create(
		std::shared_ptr<const ICollectionProvider>   collectionProvider,
		std::shared_ptr<const IDatabaseProvider>     databaseProvider,
		std::shared_ptr<const IFileSystemController> fileSystemController,
		std::shared_ptr<const IZipFactory>           zipFactory
	)
	{
		return std::make_unique<Model>(std::move(collectionProvider), std::move(databaseProvider), std::move(fileSystemController), std::move(zipFactory));
	}

public:
	explicit Model(
		std::shared_ptr<const ICollectionProvider>   collectionProvider,
		std::shared_ptr<const IDatabaseProvider>     databaseProvider,
		std::shared_ptr<const IFileSystemController> fileSystemController,
		std::shared_ptr<const IZipFactory>           zipFactory
	)
		: m_collectionProvider { std::move(collectionProvider) }
		, m_databaseProvider { std::move(databaseProvider) }
		, m_fileSystemController { std::move(fileSystemController) }
		, m_zipFactory { std::move(zipFactory) }
	{
		m_imagePlaceholder.load(":/images/image-placeholder.png");
	}

private: // QAbstractItemModel
	int rowCount(const QModelIndex& parent) const override
	{
		return parent.isValid() ? 0 : static_cast<int>(m_items.size());
	}

	QVariant data(const QModelIndex& index, const int role) const override
	{
		return index.isValid() ? GetData(index, role) : GetData(role);
	}

	bool setData(const QModelIndex& index, const QVariant& value, const int role) override
	{
		return index.isValid() ? SetData(index, value, role) : SetData(value, role);
	}

private: // Extractor::IObserver
	void OnItemsCreated(ExtractItems items) override
	{
		if (items.empty())
			return;

		m_forwarder.Forward([this, items = std::move(items)]() mutable {
			const ScopedCall insertGuard(
				[&] {
					beginInsertRows({}, static_cast<int>(m_items.size()), static_cast<int>(m_items.size() + items.size()) - 1);
				},
				[this] {
					endInsertRows();
				}
			);
			std::ranges::move(items, std::back_inserter(m_items));
		});
	}

	void OnExtractThumbnailFinished(const int row, QByteArray bytes) override
	{
		m_decoder->DecodeThumbnail(row, std::move(bytes));
	}

	void OnExtractViewImageFinished(const int row, QByteArray bytes) override
	{
		m_decoder->DecodeView(row, std::move(bytes));
	}

	void OnExtractSaveFinished(const int row, QByteArray bytes) override
	{
		if (m_saveRunning)
			m_decoder->DecodeSave(row, std::move(bytes));
	}

private: // Decoder::IObserver
	void OnDecodeThumbnailFinished(const int row, QImage image) override
	{
		m_forwarder.Forward([this, row, image = std::move(image)]() mutable {
			auto& item       = m_items[static_cast<size_t>(row)];
			item.image       = std::move(image);
			const auto index = this->index(row, 0);
			emit       dataChanged(index, index, { Qt::DecorationRole });
		});
	}

	void OnDecodeViewFinished(const int row, QImage image) override
	{
		m_forwarder.Forward([this, row, image = std::move(image)]() mutable {
			m_imageRequested         = std::move(image);
			m_imageRequestedFileName = m_items[static_cast<size_t>(row)].fileName;
			const auto index         = this->index(row, 0);
			emit       dataChanged(index, index, { ImageModelRole::Image });
		});
	}

	void OnDecodeSaveFinished(int row, QImage image) override
	{
		if (m_saveRunning)
			m_forwarder.Forward([this, row, image = std::move(image)]() mutable {
				m_items[static_cast<size_t>(row)].fullImage = std::move(image);
				const auto index                            = this->index(row, 0);
				emit       dataChanged(index, index, { ImageModelRole::Save });
				m_items[static_cast<size_t>(row)].fullImage = {};
			});
	}

private:
	QVariant GetData(const int /*role*/) const
	{
		assert(false && "unexpected role");
		return {};
	}

	QVariant GetData(const QModelIndex& index, const int role) const
	{
		const auto& item = m_items[index.row()];
		switch (role)
		{
			case Qt::DecorationRole:
				return item.image.isNull() ? m_imagePlaceholderScaled : item.image;

			case Qt::ToolTipRole:
				return QString("%1. %2\n%3")
				    .arg(
						item.book->GetRawData(BookItem::Column::AuthorFull),
						item.book->GetRawData(BookItem::Column::Title),
						item.isCover ? Tr(COVER) : Tr(IMAGE).arg(item.fileName.split('/', Qt::SkipEmptyParts).back())
					);
			case ImageModelRole::Author:
				return item.book->GetRawData(BookItem::Column::AuthorFull);

			case ImageModelRole::Title:
				return item.book->GetRawData(BookItem::Column::Title);

			case ImageModelRole::FileName:
				return item.fileName;

			case ImageModelRole::Ready:
				return !item.image.isNull();

			case ImageModelRole::Image:
				return item.fileName == m_imageRequestedFileName ? m_imageRequested : QVariant {};

			case ImageModelRole::Save:
				return item.fullImage;

			default:
				break;
		}
		return {};
	}

	bool SetData(const QVariant& value, const int role)
	{
		switch (role)
		{
			case ImageModelRole::BooksRoot:
				return Reset(value.value<IDataItem::Ptr>()), true;

			case ImageModelRole::ImageSize:
				return Util::Set(m_imageSize, value.toInt(), [&] {
					m_decoder.reset();
					for (auto& item : m_items)
						item.image = {};

					m_decoder                = std::make_unique<Decoder>(m_imageSize, *this);
					m_imagePlaceholderScaled = m_imagePlaceholder.scaled(value.toInt(), value.toInt(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
					emit dataChanged(index(0, 0), index(rowCount({}) - 1, 0), { Qt::DecorationRole });
				});

			default:
				break;
		}

		return assert(false && "unexpected role"), false;
	}

	bool SetData(const QModelIndex& index, const QVariant& value, const int role)
	{
		const auto& item = m_items[index.row()];
		switch (role)
		{
			case ImageModelRole::Prepare:
				return Prepare(index.row()), true;

			case ImageModelRole::Image:
				return m_extractors[static_cast<size_t>(item.zipId)]->RequestImage(index.row(), item.fileName), true;

			case ImageModelRole::Save:
				m_saveRunning = true;
				return m_extractors[static_cast<size_t>(item.zipId)]->SaveImage(index.row(), item.fileName), true;

			case ImageModelRole::SaveStop:
				return (m_saveRunning = false), true;

			default:
				break;
		}
		return assert(false && "unexpected role"), QAbstractListModel::setData(index, value, role);
	}

private:
	void Reset(IDataItem::Ptr root)
	{
		m_extractors.clear();
		m_decoder.reset();
		m_bookRoot = std::move(root);
		m_booksTimer->start();
	}

	void ResetImpl()
	{
		const ScopedCall resetGuard(
			[this] {
				beginResetModel();
			},
			[this] {
				endResetModel();
			}
		);

		m_items.clear();

		std::unordered_map<QString, IDataItem::Items> folders;

		const auto enumerate = [this, &folders, rootFolder = m_collectionProvider->GetActiveCollection().GetFolder()](const IDataItem& parent, const auto& r) -> void {
			static constexpr const char* FOLDERS[] { Global::COVERS, Global::IMAGES };
			for (size_t i = 0, sz = parent.GetChildCount(); i < sz; ++i)
			{
				if (auto child = parent.GetChild(i); child->To<BookItem>())
				{
					const auto folderName = QFileInfo(child->GetRawData(BookItem::Column::Folder)).completeBaseName();
					for (const auto* folder : FOLDERS)
					{
						const auto filePath = QString("%1/%2/%3.zip").arg(rootFolder, folder, folderName);
						if (m_fileSystemController->Exists(filePath))
							folders[filePath].emplace_back(child);
					}
				}
				else
				{
					r(*child, r);
				}
			}
		};
		enumerate(*m_bookRoot, enumerate);

		m_decoder = std::make_unique<Decoder>(m_imageSize, *this);
		for (int n = 0; auto&& [filePath, books] : folders)
			m_extractors.emplace_back(std::make_unique<Extractor>(n++, filePath, std::move(books), *this, m_zipFactory));
	}

	void Prepare(const int row)
	{
		auto& item = m_items[static_cast<size_t>(row)];
		item.image = m_imagePlaceholderScaled;
		m_extractors[static_cast<size_t>(item.zipId)]->ExtractImage(row, item.fileName);
	}

private:
	Util::FunctorExecutionForwarder              m_forwarder;
	std::shared_ptr<const ICollectionProvider>   m_collectionProvider;
	std::shared_ptr<const IDatabaseProvider>     m_databaseProvider;
	std::shared_ptr<const IFileSystemController> m_fileSystemController;
	std::shared_ptr<const IZipFactory>           m_zipFactory;

	int                     m_imageSize { -1 };
	IDataItem::Ptr          m_bookRoot;
	std::unique_ptr<QTimer> m_booksTimer { Util::CreateUiTimer([this] {
		ResetImpl();
	}) };

	std::unique_ptr<Decoder>                m_decoder;
	std::vector<std::unique_ptr<Extractor>> m_extractors;

	ExtractItems m_items;
	QImage       m_imagePlaceholder, m_imagePlaceholderScaled, m_imageRequested;
	QString      m_imageRequestedFileName;

	std::atomic_bool m_saveRunning { false };
};

class ModelFiltered final : public QSortFilterProxyModel
{
public:
	static std::unique_ptr<QAbstractItemModel> Create(
		std::shared_ptr<const ICollectionProvider>   collectionProvider,
		std::shared_ptr<const IDatabaseProvider>     databaseProvider,
		std::shared_ptr<const IFileSystemController> fileSystemController,
		std::shared_ptr<const IZipFactory>           zipFactory,
		QObject*                                     parent = nullptr
	)
	{
		return std::make_unique<ModelFiltered>(std::move(collectionProvider), std::move(databaseProvider), std::move(fileSystemController), std::move(zipFactory), parent);
	}

public:
	ModelFiltered(
		std::shared_ptr<const ICollectionProvider>   collectionProvider,
		std::shared_ptr<const IDatabaseProvider>     databaseProvider,
		std::shared_ptr<const IFileSystemController> fileSystemController,
		std::shared_ptr<const IZipFactory>           zipFactory,
		QObject*                                     parent
	)
		: QSortFilterProxyModel(parent)
		, m_sourceModel { Model::Create(std::move(collectionProvider), std::move(databaseProvider), std::move(fileSystemController), std::move(zipFactory)) }
	{
		QSortFilterProxyModel::setSourceModel(m_sourceModel.get());
	}

private: // QAbstractItemModel
	bool setData(const QModelIndex& index, const QVariant& value, const int role) override
	{
		switch (role)
		{
			case ImageModelRole::Filter:
				return Util::Set(
					m_filter,
					value.toString(),
					[this] {
						BEGIN_FILTER_CHANGE;
					},
					[this] {
						END_FILTER_CHANGE;
					}
				);

			default:
				break;
		}

		return QSortFilterProxyModel::setData(index, value, role);
	}

private: // QSortFilterProxyModel
	bool filterAcceptsRow(const int sourceRow, const QModelIndex& sourceParent) const override
	{
		if (m_filter.isEmpty())
			return true;

		const auto index = m_sourceModel->index(sourceRow, 0, sourceParent);
		return index.data(ImageModelRole::Author).toString().contains(m_filter, Qt::CaseInsensitive) || index.data(ImageModelRole::Title).toString().contains(m_filter, Qt::CaseInsensitive);
	}

private:
	PropagateConstPtr<QAbstractItemModel> m_sourceModel;
	QString                               m_filter;
};

} // namespace

ImageModel::ImageModel(
	std::shared_ptr<const ICollectionProvider>   collectionProvider,
	std::shared_ptr<const IDatabaseProvider>     databaseProvider,
	std::shared_ptr<const IFileSystemController> fileSystemController,
	std::shared_ptr<const IZipFactory>           zipFactory
)
	: m_model { ModelFiltered::Create(std::move(collectionProvider), std::move(databaseProvider), std::move(fileSystemController), std::move(zipFactory)) }
{
	QIdentityProxyModel::setSourceModel(m_model.get());
}

ImageModel::~ImageModel() = default;
