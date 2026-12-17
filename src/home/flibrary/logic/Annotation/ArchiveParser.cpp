#include "ArchiveParser.h"

#include <ranges>

#include <QFile>
#include <QFileInfo>

#include "fnd/FindPair.h"
#include "fnd/IsOneOf.h"
#include "fnd/ScopedCall.h"
#include "fnd/try.h"

#include "interface/localization.h"

#include "data/DataItem.h"
#include "djvu/djvu.h"
#include "pdf/pdf.h"
#include "shared/ZipProgressCallback.h"
#include "util/EpubParser.h"
#include "util/ImageRestore.h"
#include "util/ImageUtil.h"
#include "util/MobiParser.h"
#include "util/xml/SaxParser.h"
#include "util/xml/XmlAttributes.h"

#include "Constant.h"
#include "QtTypes.h"
#include "log.h"
#include "zip.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

constexpr auto CONTEXT     = "Annotation";
constexpr auto CONTENT     = QT_TRANSLATE_NOOP("Annotation", "Content");
constexpr auto DESCRIPTION = QT_TRANSLATE_NOOP("Annotation", "Description");
constexpr auto FILE_EMPTY  = QT_TRANSLATE_NOOP("Annotation", "File is empty");
TR_DEF

constexpr auto ID_KEY                 = u"id";
constexpr auto A_KEY                  = u"a";
constexpr auto P_KEY                  = u"p";
constexpr auto EMPHASIS               = u"emphasis";
constexpr auto DESCRIPTION_NODE       = u"FictionBook/description/";
constexpr auto TRANSLATOR             = u"FictionBook/description/title-info/translator";
constexpr auto TRANSLATOR_FIRST_NAME  = u"FictionBook/description/title-info/translator/first-name";
constexpr auto TRANSLATOR_MIDDLE_NAME = u"FictionBook/description/title-info/translator/middle-name";
constexpr auto TRANSLATOR_LAST_NAME   = u"FictionBook/description/title-info/translator/last-name";
constexpr auto TRANSLATOR_NICKNAME    = u"FictionBook/description/title-info/translator/nickname";
constexpr auto ANNOTATION             = u"FictionBook/description/title-info/annotation";
constexpr auto KEYWORDS               = u"FictionBook/description/title-info/keywords";
constexpr auto LANG                   = u"FictionBook/description/title-info/lang";
constexpr auto LANG_SRC               = u"FictionBook/description/title-info/src-lang";
constexpr auto BINARY                 = u"FictionBook/binary";
constexpr auto COVERPAGE_IMAGE        = u"FictionBook/description/title-info/coverpage/image";
constexpr auto SECTION                = u"section";
constexpr auto SECTION_TITLE          = u"section/title";
constexpr auto SECTION_TITLE_P        = u"section/title/p";
constexpr auto SECTION_TITLE_P_STRONG = u"section/title/p/strong";
constexpr auto EPIGRAPH               = u"FictionBook/body/epigraph";
constexpr auto EPIGRAPH_P             = u"FictionBook/body/epigraph/p";
constexpr auto EPIGRAPH_AUTHOR        = u"FictionBook/body/epigraph/text-author";
constexpr auto PUBLISH_INFO_PUBLISHER = u"FictionBook/description/publish-info/publisher";
constexpr auto PUBLISH_INFO_CITY      = u"FictionBook/description/publish-info/city";
constexpr auto PUBLISH_INFO_YEAR      = u"FictionBook/description/publish-info/year";
constexpr auto PUBLISH_INFO_ISBN      = u"FictionBook/description/publish-info/isbn";
constexpr auto BODY                   = u"FictionBook/body/";
constexpr auto FICTION_BOOK           = u"FictionBook";

constexpr std::pair<const char16_t*, const char16_t*> ANNOTATION_REPLACE_TAGS[] {
	{ EMPHASIS, u"em" },
	{ u"style",   u"" }
};

constexpr std::pair<const char16_t*, const char16_t*> ANNOTATION_REPLACE_ATTRIBUTE_NAME[] {
	{ u"l:href", u"href" },
};

QStringView AnnotationReplaceAttributeName(const QStringView name)
{
	const auto it = std::ranges::find_if(ANNOTATION_REPLACE_ATTRIBUTE_NAME, [&](const auto& item) {
		return name == item.first;
	});
	return it == std::end(ANNOTATION_REPLACE_ATTRIBUTE_NAME) ? name : it->second;
}

void ExtractBookImages(
	const QString&                                rootFolder,
	const IDataItem&                              book,
	const ISettings&                              settings,
	std::vector<std::pair<QString, QByteArray>>&  srcCovers,
	IAnnotationController::IDataProvider::Covers& dstCovers,
	const Util::IImageRestorer&                   imageRestorer
)
{
	std::multimap<int, QByteArray> covers;

	imageRestorer
		.ExtractBookImages(QString("%1/%2").arg(rootFolder, book.GetRawData(BookItem::Column::Folder)), book.GetRawData(BookItem::Column::FileName), settings, [&](QString name, bool, QByteArray data) {
			bool       ok = false;
			const auto id = name.toInt(&ok);
			if (ok)
				covers.emplace(id, std::move(data));
			else
				dstCovers.emplace_back(std::move(name), std::move(data));

			return false;
		});

	std::ranges::transform(std::move(covers), std::back_inserter(dstCovers), [](auto&& item) {
		return IAnnotationController::IDataProvider::Cover { QString::number(item.first), std::move(item.second) };
	});

	std::ranges::transform(
		std::move(srcCovers) | std::views::filter([](const auto& item) {
			return !item.second.isNull();
		}),
		std::back_inserter(dstCovers),
		[](auto&& item) {
			return IAnnotationController::IDataProvider::Cover { std::move(item.first), std::move(item.second) };
		}
	);
}

#define IMAGE_EXTRACTOR_FILE_TYPE_ITEMS_X_MACRO                                                                                                                                                                \
	IMAGE_EXTRACTOR_FILE_TYPE_ITEM(DjVu)                                                                                                                                                                       \
	IMAGE_EXTRACTOR_FILE_TYPE_ITEM(Pdf)

enum class FileType
{
	Unknown = -1,
	Fb2,
	Epub,
	Mobi,
	Img,
#define IMAGE_EXTRACTOR_FILE_TYPE_ITEM(NAME) NAME,
	IMAGE_EXTRACTOR_FILE_TYPE_ITEMS_X_MACRO
#undef IMAGE_EXTRACTOR_FILE_TYPE_ITEM
		Zip,
};

using ParseImpl = Util::CommonParser::ParseResult (*)(QIODevice& stream, Util::CommonParser::Mode mode);

template <FileType T>
ParseImpl GetParser() = delete;

template <>
ParseImpl GetParser<FileType::Mobi>()
{
	return &Util::MobiParser::Parse;
}

template <>
ParseImpl GetParser<FileType::Epub>()
{
	return &Util::EpubParser::Parse;
}

Util::CommonParser::ParseResult ParseImg(QIODevice& stream, Util::CommonParser::Mode)
{
	Util::CommonParser::ParseResult result;
	result.images.emplace_back("cover", stream.readAll());
	result.coverExists = true;
	return result;
}

template <>
ParseImpl GetParser<FileType::Img>()
{
	return &ParseImg;
}

class IParser // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IParser() = default;

	virtual ArchiveParser::Data Parse(const QString& rootFolder, const IDataItem& book, std::unique_ptr<IProgressController::IProgressItem> progressItem) = 0;
};

class Fb2Parser final
    : public Util::SaxParser
    , public IParser
{
public:
	static std::unique_ptr<IParser> Create(QIODevice& ioDevice, std::shared_ptr<const ISettings> settings, std::shared_ptr<const Util::IImageRestorer> imageRestorer)
	{
		return std::make_unique<Fb2Parser>(ioDevice, std::move(settings), std::move(imageRestorer));
	}

public:
	Fb2Parser(QIODevice& ioDevice, std::shared_ptr<const ISettings> settings, std::shared_ptr<const Util::IImageRestorer> imageRestorer)
		: SaxParser(ioDevice)
		, m_settings { std::move(settings) }
		, m_imageRestorer { std::move(imageRestorer) }
		, m_ioDevice { ioDevice }
		, m_total { m_ioDevice.size() }
	{
		m_data.content->SetData(Tr(CONTENT), NavigationItem::Column::Title);
		m_data.description->SetData(Tr(DESCRIPTION), NavigationItem::Column::Title);
	}

private: // IParser
	ArchiveParser::Data Parse(const QString& rootFolder, const IDataItem& book, std::unique_ptr<IProgressController::IProgressItem> progressItem) override
	{
		if (m_total == 0)
		{
			m_data.error = Tr(FILE_EMPTY);
			PLOGE << m_data.error;
			return m_data;
		}

		m_progressItem = std::move(progressItem);

		SaxParser::Parse();
		if (const auto it = std::ranges::find_if(
				m_covers,
				[&](const auto& item) {
					return item.first == m_coverpage;
				}
			);
		    it != m_covers.end())
			m_data.covers.emplace_back(std::move(it->first), std::move(it->second));

		ExtractBookImages(rootFolder, book, *m_settings, m_covers, m_data.covers, *m_imageRestorer);

		return m_data;
	}

private: // Util::SaxParser
	bool OnStartElement(const QStringView name, const QStringView path, const Util::XmlAttributes& attributes) override
	{
		if (name.compare(A_KEY, Qt::CaseInsensitive) == 0)
			m_href = attributes.GetAttribute(m_hrefLink).toString();

		if (m_annotationMode)
		{
			const auto it = std::ranges::find_if(ANNOTATION_REPLACE_TAGS, [&](const auto& item) {
				return name == item.first;
			});
			if (const auto replacedName = it == std::end(ANNOTATION_REPLACE_TAGS) ? name : it->second; !replacedName.isEmpty())
			{
				const ScopedCall nodeGuard(
					[&] {
						m_data.annotation.append(QString("<%1").arg(replacedName));
					},
					[&] {
						m_data.annotation.append(QString(">"));
					}
				);
				for (size_t i = 0, sz = attributes.GetCount(); i < sz; ++i)
					m_data.annotation.append(QString(R"( %1="%2")").arg(AnnotationReplaceAttributeName(attributes.GetName(i)), attributes.GetValue(i)));
			}
		}

		m_textMode = path.startsWith(BODY) && (name.compare(P_KEY, Qt::CaseInsensitive) == 0 || name.compare(EMPHASIS, Qt::CaseInsensitive) == 0);

		if (path.startsWith(DESCRIPTION_NODE, Qt::CaseInsensitive))
		{
			m_currentDescriptionItem = m_currentDescriptionItem->AppendChild(NavigationItem::Create()).get();
			m_currentDescriptionItem->SetData(name.toString());
			for (size_t i = 0, sz = attributes.GetCount(); i < sz; ++i)
				m_currentDescriptionItem->AppendChild(NavigationItem::Create())->SetData(QString("%1: %2").arg(attributes.GetName(i), attributes.GetValue(i)));
		}

		using ParseElementFunction = bool (Fb2Parser::*)(const Util::XmlAttributes&);
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{    FICTION_BOOK,    &Fb2Parser::OnStartElementFictionBook },
            { COVERPAGE_IMAGE, &Fb2Parser::OnStartElementCoverpageImage },
            {          BINARY,         &Fb2Parser::OnStartElementBinary },
			{         SECTION,        &Fb2Parser::OnStartElementSection },
            {      TRANSLATOR,     &Fb2Parser::OnStartElementTranslator },
            {      ANNOTATION,     &Fb2Parser::OnStartElementAnnotation },
		};

		return SaxParser::Parse(*this, PARSERS, path, attributes);
	}

	bool OnEndElement(const QStringView name, const QStringView path) override
	{
		const auto percents = std::lround(100 * m_ioDevice.pos() / m_total);
		if (m_percents < percents)
		{
			m_progressItem->Increment(percents - m_percents);
			m_percents = percents;
		}

		using ParseElementFunction = bool (Fb2Parser::*)();
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{    SECTION,    &Fb2Parser::OnEndElementSection },
			{ ANNOTATION, &Fb2Parser::OnEndElementAnnotation },
		};

		const auto result = SaxParser::Parse(*this, PARSERS, path);

		if (m_annotationMode)
		{
			const auto it = std::ranges::find_if(ANNOTATION_REPLACE_TAGS, [&](const auto& item) {
				return name == item.first;
			});
			if (const auto replacedName = it == std::end(ANNOTATION_REPLACE_TAGS) ? name : it->second; !replacedName.isEmpty())
				m_data.annotation.append(QString("</%1>").arg(replacedName));
		}

		if (path.startsWith(DESCRIPTION_NODE, Qt::CaseInsensitive))
			m_currentDescriptionItem = m_currentDescriptionItem->GetParent();

		return result;
	}

	bool OnCharacters(const QStringView path, const QStringView value) override
	{
		using ParseCharacterFunction = bool (Fb2Parser::*)(const QString&);
		using ParseCharacterItem     = std::pair<const char16_t*, ParseCharacterFunction>;
		static constexpr ParseCharacterItem PARSERS[] {
			{             ANNOTATION,           &Fb2Parser::ParseAnnotation },
			{               KEYWORDS,             &Fb2Parser::ParseKeywords },
			{                   LANG,                 &Fb2Parser::ParseLang },
			{               LANG_SRC,              &Fb2Parser::ParseSrcLang },
			{                 BINARY,               &Fb2Parser::ParseBinary },
			{          SECTION_TITLE,         &Fb2Parser::ParseSectionTitle },
			{        SECTION_TITLE_P,         &Fb2Parser::ParseSectionTitle },
			{ SECTION_TITLE_P_STRONG,         &Fb2Parser::ParseSectionTitle },
			{               EPIGRAPH,             &Fb2Parser::ParseEpigraph },
			{             EPIGRAPH_P,             &Fb2Parser::ParseEpigraph },
			{        EPIGRAPH_AUTHOR,       &Fb2Parser::ParseEpigraphAuthor },
			{  TRANSLATOR_FIRST_NAME,  &Fb2Parser::ParseTranslatorFirstName },
			{   TRANSLATOR_LAST_NAME,   &Fb2Parser::ParseTranslatorLastName },
			{ TRANSLATOR_MIDDLE_NAME, &Fb2Parser::ParseTranslatorMiddleName },
			{    TRANSLATOR_NICKNAME,   &Fb2Parser::ParseTranslatorNickname },
			{ PUBLISH_INFO_PUBLISHER, &Fb2Parser::ParsePublishInfoPublisher },
			{      PUBLISH_INFO_CITY,      &Fb2Parser::ParsePublishInfoCity },
			{      PUBLISH_INFO_YEAR,      &Fb2Parser::ParsePublishInfoYear },
			{      PUBLISH_INFO_ISBN,      &Fb2Parser::ParsePublishInfoIsbn },
		};

		if (m_textMode)
		{
			m_data.textSize  += value.length();
			m_data.wordCount += value.split(' ', Qt::SkipEmptyParts).size();
		}

		if (m_annotationMode)
			m_data.annotation.append(value);

		if (path.startsWith(DESCRIPTION_NODE, Qt::CaseInsensitive))
			if (!value.isEmpty())
				m_currentDescriptionItem->SetData(QString("%1: %2").arg(m_currentDescriptionItem->GetData(), value));

		return SaxParser::Parse(*this, PARSERS, path, value.toString());
	}

	bool OnWarning(const size_t line, const size_t column, const QString& text) override
	{
		return Log(line, column, text, plog::Severity::warning);
	}

	bool OnError(const size_t line, const size_t column, const QString& text) override
	{
		return Log(line, column, text, plog::Severity::error);
	}

	bool OnFatalError(const size_t line, const size_t column, const QString& text) override
	{
		return Log(line, column, text, plog::Severity::fatal);
	}

private:
	bool Log(const size_t line, const size_t column, const QString& text, const plog::Severity severity)
	{
		m_data.error = text;
		LOG(severity) << line << ":" << column << " " << text;
		return true;
	}

	bool OnStartElementFictionBook(const Util::XmlAttributes& attributes)
	{
		for (size_t i = 0, sz = attributes.GetCount(); i < sz; ++i)
			if (const auto attributeName = attributes.GetName(i); attributeName.startsWith(u"xmlns:"))
				return (m_hrefLink = Last(attributeName, attributeName.length() - 6).toString() + ":href"), true;

		return true;
	}

	bool OnStartElementCoverpageImage(const Util::XmlAttributes& attributes)
	{
		m_coverpage   = attributes.GetAttribute(m_hrefLink).toString();
		const auto it = std::ranges::find_if(m_coverpage, [](const auto ch) {
			return ch != '#';
		});
		m_coverpage   = Last(m_coverpage, std::distance(it, m_coverpage.end())).toString();

		return true;
	}

	bool OnStartElementBinary(const Util::XmlAttributes& attributes)
	{
		m_covers.emplace_back(attributes.GetAttribute(ID_KEY).toString(), QByteArray {});
		return true;
	}

	bool OnStartElementSection(const Util::XmlAttributes&)
	{
		m_currentContentItem = m_currentContentItem->AppendChild(NavigationItem::Create()).get();
		return true;
	}

	bool OnStartElementTranslator(const Util::XmlAttributes&)
	{
		m_data.translators->AppendChild(AuthorItem::Create());
		return true;
	}

	bool OnStartElementAnnotation(const Util::XmlAttributes&)
	{
		m_annotationMode = true;
		return true;
	}

	bool OnEndElementSection()
	{
		auto       title  = m_currentContentItem->GetData(NavigationItem::Column::Title).simplified();
		const auto remove = title.isEmpty();
		m_currentContentItem->SetData(std::move(title), NavigationItem::Column::Title);
		m_currentContentItem = m_currentContentItem->GetParent();
		if (remove)
			m_currentContentItem->RemoveChild();

		return true;
	}

	bool OnEndElementAnnotation()
	{
		m_annotationMode = false;
		return true;
	}

	bool ParseAnnotation(const QString& value)
	{
		m_data.annotation.append(value);
		return true;
	}

	bool ParseKeywords(const QString& value)
	{
		std::ranges::copy(value.split(",", Qt::SkipEmptyParts), std::back_inserter(m_data.keywords));
		return true;
	}

	bool ParseLang(const QString& value)
	{
		m_data.language = value;
		return true;
	}

	bool ParseSrcLang(const QString& value)
	{
		m_data.sourceLanguage = value;
		return true;
	}

	bool ParseBinary(const QString& value)
	{
		m_covers.back().second = QByteArray::fromBase64(value.toUtf8());
		return true;
	}

	bool ParseSectionTitle(const QString& value)
	{
		if (std::ranges::all_of(value, [](auto c) {
				return c.isDigit();
			}))
			return true;

		auto currentValue = m_currentContentItem->GetData(NavigationItem::Column::Title);
		m_currentContentItem->SetData(currentValue.append(currentValue.isEmpty() ? "" : ". ").append(value), NavigationItem::Column::Title);
		return true;
	}

	bool ParseEpigraph(const QString& value)
	{
		m_data.epigraph = value;
		return true;
	}

	bool ParseEpigraphAuthor(const QString& value)
	{
		m_data.epigraphAuthor = value;
		return true;
	}

	bool ParseTranslatorFirstName(const QString& value)
	{
		return ParseTranslatorName(value, AuthorItem::Column::FirstName);
	}

	bool ParseTranslatorLastName(const QString& value)
	{
		return ParseTranslatorName(value, AuthorItem::Column::LastName);
	}

	bool ParseTranslatorMiddleName(const QString& value)
	{
		return ParseTranslatorName(value, AuthorItem::Column::MiddleName);
	}

	bool ParseTranslatorNickname(const QString& value)
	{
		return ParseTranslatorName(value, AuthorItem::Column::LastName, true);
	}

	bool ParsePublishInfoPublisher(const QString& value)
	{
		m_data.publishInfo.publisher = value;
		return true;
	}

	bool ParsePublishInfoCity(const QString& value)
	{
		m_data.publishInfo.city = value;
		return true;
	}

	bool ParsePublishInfoYear(const QString& value)
	{
		m_data.publishInfo.year = value;
		return true;
	}

	bool ParsePublishInfoIsbn(const QString& value)
	{
		m_data.publishInfo.isbn = value;
		return true;
	}

private:
	bool ParseTranslatorName(const QString& value, const int column, const bool ifEmpty = false) const
	{
		assert(m_data.translators->GetChildCount() > 0);
		const auto translator = m_data.translators->GetChild(m_data.translators->GetChildCount() - 1);
		if (!ifEmpty || translator->GetData(column).isEmpty())
			translator->SetData(value, column);
		return true;
	}

private:
	std::shared_ptr<const ISettings>                    m_settings;
	std::shared_ptr<const Util::IImageRestorer>         m_imageRestorer;
	QIODevice&                                          m_ioDevice;
	int64_t                                             m_total;
	std::unique_ptr<IProgressController::IProgressItem> m_progressItem;

	ArchiveParser::Data                         m_data;
	QString                                     m_hrefLink;
	QString                                     m_href;
	QString                                     m_coverpage;
	IDataItem*                                  m_currentContentItem { m_data.content.get() };
	IDataItem*                                  m_currentDescriptionItem { m_data.description.get() };
	std::vector<std::pair<QString, QByteArray>> m_covers;
	int64_t                                     m_percents { 0 };
	bool                                        m_textMode { false };
	bool                                        m_annotationMode { false };
};

class CommonParser final : public IParser
{
public:
	template <FileType T>
	static std::unique_ptr<IParser> Create(QIODevice& ioDevice, std::shared_ptr<const ISettings> settings, std::shared_ptr<const Util::IImageRestorer> imageRestorer)
	{
		return std::make_unique<CommonParser>(GetParser<T>(), ioDevice, std::move(settings), std::move(imageRestorer));
	}

public:
	CommonParser(const ParseImpl parser, QIODevice& ioDevice, std::shared_ptr<const ISettings> settings, std::shared_ptr<const Util::IImageRestorer> imageRestorer)
		: m_parser { parser }
		, m_ioDevice { ioDevice }
		, m_settings { std::move(settings) }
		, m_imageRestorer { std::move(imageRestorer) }
	{
	}

private: // IParser
	ArchiveParser::Data Parse(const QString& rootFolder, const IDataItem& book, std::unique_ptr<IProgressController::IProgressItem>) override
	{
		auto                parsed = m_parser(m_ioDevice, Util::CommonParser::Mode::Images | Util::CommonParser::Mode::TextsStatistics);
		ArchiveParser::Data result {
			.annotation = parsed.annotation.replace(R"(\n)", "\n<br>"),
			.language   = std::move(parsed.language),
			.covers     = parsed.images | std::views::as_rvalue | std::views::transform([](auto&& item) {
						  return IAnnotationController::IDataProvider::Cover { .name = std::move(item.id), .bytes = std::move(item.body) };
																										 }
                        )
			        | std::ranges::to<std::vector>(),
			.publishInfo = { .publisher = std::move(parsed.publisher), .city = std::move(parsed.city), .year = std::move(parsed.year), .isbn = std::move(parsed.isbn) },
			.textSize    = parsed.textSize,
			.wordCount   = parsed.wordCount
		};
		std::vector<std::pair<QString, QByteArray>> _;
		ExtractBookImages(rootFolder, book, *m_settings, _, result.covers, *m_imageRestorer);

		return result;
	}

private:
	const ParseImpl                             m_parser;
	QIODevice&                                  m_ioDevice;
	std::shared_ptr<const ISettings>            m_settings;
	std::shared_ptr<const Util::IImageRestorer> m_imageRestorer;
};

using ImageExtractorImpl = QByteArray (*)(QIODevice& stream);
template <FileType T>
ImageExtractorImpl GetImageExtractorImpl() noexcept = delete;
#define IMAGE_EXTRACTOR_FILE_TYPE_ITEM(NAME) template <> ImageExtractorImpl GetImageExtractorImpl<FileType::NAME>() noexcept { return &NAME::GetCover; }
IMAGE_EXTRACTOR_FILE_TYPE_ITEMS_X_MACRO
#undef IMAGE_EXTRACTOR_FILE_TYPE_ITEM

class ImageExtractor final : public IParser
{
public:
	template <FileType T>
	static std::unique_ptr<IParser> Create(QIODevice& ioDevice, std::shared_ptr<const ISettings>, std::shared_ptr<const Util::IImageRestorer>)
	{
		return std::make_unique<ImageExtractor>(ioDevice, GetImageExtractorImpl<T>());
	}

	ImageExtractor(QIODevice& ioDevice, const ImageExtractorImpl imageExtractor)
		: m_ioDevice { ioDevice }
		, m_imageExtractor { imageExtractor }
	{
	}

private: // IParser
	ArchiveParser::Data Parse(const QString& /*rootFolder*/, const IDataItem& /*book*/, std::unique_ptr<IProgressController::IProgressItem> /*progressItem*/) override
	{
		ArchiveParser::Data result;
		if (auto bytes = m_imageExtractor(m_ioDevice); !bytes.isEmpty())
			result.covers.emplace_back(Global::COVER, std::move(bytes));
		return result;
	}

private:
	QIODevice&         m_ioDevice;
	ImageExtractorImpl m_imageExtractor;
};

class StubParser final : public IParser
{
public:
	static std::unique_ptr<IParser> Create(QIODevice&, std::shared_ptr<const ISettings>, std::shared_ptr<const Util::IImageRestorer>)
	{
		return std::make_unique<StubParser>();
	}

private: // IParser
	ArchiveParser::Data Parse(const QString& /*rootFolder*/, const IDataItem& /*book*/, std::unique_ptr<IProgressController::IProgressItem> /*progressItem*/) override
	{
		return {};
	}
};

} // namespace

class ArchiveParser::Impl
{
public:
	explicit Impl(
		std::shared_ptr<const ICollectionProvider>  collectionProvider,
		std::shared_ptr<IProgressController>        progressController,
		std::shared_ptr<const Util::IImageRestorer> imageRestorer,
		const std::shared_ptr<const ILogicFactory>& logicFactory
	)
		: m_collectionProvider { std::move(collectionProvider) }
		, m_progressController { std::move(progressController) }
		, m_imageRestorer { std::move(imageRestorer) }
		, m_logicFactory { logicFactory }
	{
	}

	[[nodiscard]] std::shared_ptr<IProgressController> GetProgressController() const
	{
		return m_progressController;
	}

	[[nodiscard]] Data Parse(const IDataItem& book) const
	{
		try
		{
			assert(m_collectionProvider->ActiveCollectionExists());

			auto data = ParseFile(book);

			return data;
		}
		catch (const std::exception& ex)
		{
			PLOGE << ex.what();
		}
		catch (...)
		{
			PLOGE << "Unknown error";
		}
		return {};
	}

	void Stop() const
	{
		m_progressController->Stop();
	}

private:
	using FileTypePair = std::pair<FileType, bool /*parser exists*/>;
	static constexpr std::pair<const char*, FileTypePair> TYPES[] {
		{  "fb2",  { FileType::Fb2, true } },
        { "epub", { FileType::Epub, true } },
        { "mobi", { FileType::Mobi, true } },
        { "azw3", { FileType::Mobi, true } },
		{ "djvu", { FileType::DjVu, true } },
        {  "djv", { FileType::DjVu, true } },
        {  "pdf",  { FileType::Pdf, true } },
        {  "fbd",  { FileType::Fb2, true } },
		{  "zip", { FileType::Zip, false } },
        {   "7z", { FileType::Zip, false } },
        {  "rar", { FileType::Zip, false } },
	};

	static FileTypePair GetFileType(const QString& ext)
	{
		constexpr FileTypePair unknown { FileType::Unknown, false };
		return FindSecond(TYPES, ext.toUtf8().constData(), unknown, PszComparer {});
	}

	Data ParseFile(const IDataItem& book) const
	{
		const auto& collection = m_collectionProvider->GetActiveCollection();
		const auto  folder     = QString("%1/%2").arg(collection.GetFolder(), book.GetRawData(BookItem::Column::Folder));
		if (!QFile::exists(folder))
		{
			PLOGW << folder << " not found";
			return {};
		}

		auto parseProgressItem = m_progressController->Add(100);

		const auto zip = TRY(QString("open %1").arg(folder), [&] {
			return std::make_unique<Zip>(folder, ILogicFactory::Lock(m_logicFactory)->CreateZipProgressCallback(m_progressController));
		});
		if (!zip)
			return {};

		auto [fileName, fileType] = [&]() -> std::pair<QString, FileType> {
			auto            file = book.GetRawData(BookItem::Column::FileName);
			const QFileInfo fileInfo(file);
			const auto      ext = fileInfo.suffix().toLower();
			if (const auto [type, _] = GetFileType(ext); type != FileType::Unknown)
				return std::make_pair(std::move(file), type);

			if (Util::IsImage(file))
				return std::make_pair(std::move(file), FileType::Img);

			auto zipFileList = zip->GetFileNameList();
			if (const auto it = std::ranges::find_if(
					zipFileList,
					[&file, completeBaseName = fileInfo.completeBaseName()](const QString& item) {
						const QFileInfo itemFileInfo(item);
						return itemFileInfo.suffix().toLower() == "fbd"
				            && (file.compare(itemFileInfo.completeBaseName(), Qt::CaseInsensitive) == 0 || completeBaseName.compare(itemFileInfo.completeBaseName(), Qt::CaseInsensitive) == 0);
					}
				);
			    it != zipFileList.end())
				return std::make_pair(std::move(*it), FileType::Fb2);

			return {};
		}();

		if (fileName.isEmpty())
			return {};

		const auto stream = zip->Read(fileName);

		auto [sibZip, subStream, images] = [&]() -> std::tuple<std::unique_ptr<const Zip>, std::unique_ptr<ZipDetails::Stream>, std::vector<std::pair<QString, QByteArray>>> {
			if (fileType != FileType::Zip)
				return {};

			auto subZipPtr = TRY(QString("open %1").arg(fileName), [&] {
				return std::make_unique<Zip>(stream->GetStream());
			});
			if (!subZipPtr)
				return {};

			auto zipFileList = subZipPtr->GetFileNameList();
			if (zipFileList.size() == 1)
			{
				const QFileInfo fileInfo(zipFileList.front());
				const auto      ext = fileInfo.suffix().toLower();
				fileType            = GetFileType(ext).first;
				if (!IsOneOf(fileType, FileType::Unknown, FileType::Zip))
				{
					auto subSubStream = subZipPtr->Read(zipFileList.front());
					return std::make_tuple(std::move(subZipPtr), std::move(subSubStream), std::vector<std::pair<QString, QByteArray>> {});
				}
			}

			for (const auto& [ext, type] : TYPES | std::views::filter([](const auto& item) {
											   return item.second.second;
										   }))
			{
				if (const auto it = std::ranges::find_if(
						zipFileList,
						[=](const QString& item) {
							return QFileInfo(item).suffix().toLower() == ext;
						}
					);
				    it != zipFileList.end())
				{
					fileType          = type.first;
					auto subSubStream = subZipPtr->Read(*it);
					return std::make_tuple(std::move(subZipPtr), std::move(subSubStream), std::vector<std::pair<QString, QByteArray>> {});
				}
			}

			auto imageBodies = zipFileList | std::views::as_rvalue | std::views::filter(&Util::IsImage) | std::views::transform([&](auto&& id) {
								   auto result   = std::make_pair(std::forward<QString>(id), QByteArray {});
								   result.second = subZipPtr->Read(result.first)->GetStream().readAll();
								   return result;
							   })
			                 | std::ranges::to<std::vector>();

			return std::make_tuple(std::unique_ptr<const Zip> {}, std::unique_ptr<ZipDetails::Stream> {}, std::move(imageBodies));
		}();

		using ParserCreator = std::unique_ptr<IParser> (*)(QIODevice&, std::shared_ptr<const ISettings>, std::shared_ptr<const Util::IImageRestorer>);
		static constexpr std::pair<FileType, ParserCreator> parsers[] {
			{  FileType::Fb2,                      &Fb2Parser::Create },
			{ FileType::Epub,   &CommonParser::Create<FileType::Epub> },
			{ FileType::Mobi,   &CommonParser::Create<FileType::Mobi> },
			{ FileType::DjVu, &ImageExtractor::Create<FileType::DjVu> },
			{  FileType::Pdf,  &ImageExtractor::Create<FileType::Pdf> },
			{  FileType::Img,    &CommonParser::Create<FileType::Img> },
		};

		const auto parserCreator = FindSecond(parsers, fileType, &StubParser::Create);
		const auto parser        = std::invoke(parserCreator, std::ref(subStream ? subStream->GetStream() : stream->GetStream()), ILogicFactory::Lock(m_logicFactory)->CreateSettingsStub(), m_imageRestorer);
		auto       result        = parser->Parse(collection.GetFolder(), book, std::move(parseProgressItem));
		if (result.covers.empty())
			std::ranges::transform(images | std::views::as_rvalue, std::back_inserter(result.covers), [](auto&& item) {
				return IAnnotationController::IDataProvider::Cover { .name = std::move(item.first), .bytes = std::move(item.second) };
			});
		return result;
	}

private:
	PropagateConstPtr<const ICollectionProvider, std::shared_ptr> m_collectionProvider;
	std::shared_ptr<IProgressController>                          m_progressController;
	std::shared_ptr<const Util::IImageRestorer>                   m_imageRestorer;
	std::weak_ptr<const ILogicFactory>                            m_logicFactory;
};

ArchiveParser::ArchiveParser(
	std::shared_ptr<ICollectionProvider>        collectionProvider,
	std::shared_ptr<IProgressController>        progressController,
	std::shared_ptr<const Util::IImageRestorer> imageRestorer,
	const std::shared_ptr<const ILogicFactory>& logicFactory
)
	: m_impl(std::move(collectionProvider), std::move(progressController), std::move(imageRestorer), logicFactory)
{
	PLOGV << "AnnotationParser created";
}

ArchiveParser::~ArchiveParser()
{
	PLOGV << "AnnotationParser destroyed";
}

std::shared_ptr<IProgressController> ArchiveParser::GetProgressController() const
{
	return m_impl->GetProgressController();
}

ArchiveParser::Data ArchiveParser::Parse(const IDataItem& dataItem) const
{
	return m_impl->Parse(dataItem);
}

void ArchiveParser::Stop() const
{
	m_impl->Stop();
}
