#include <mutex>
#include <ranges>

#include <QBuffer>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

#include "fnd/FindPair.h"
#include "fnd/ISettings.h"
#include "fnd/ScopedCall.h"

#include "interface/INoSqlRequester.h"
#include "interface/IRequester.h"
#include "interface/constants/ProductConstant.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/localization.h"
#include "interface/logic/IAnnotationController.h"
#include "interface/logic/ICollectionProvider.h"

#include "util/xml/SaxParser.h"
#include "util/xml/XmlAttributes.h"
#include "util/xml/XmlWriter.h"

#include "root.h"

#include "config/version.h"

namespace HomeCompa::Opds {

namespace {

constexpr auto CONTEXT = "opds";
constexpr auto HOME    = QT_TRANSLATE_NOOP("opds", "%1 Home");
constexpr auto READ    = QT_TRANSLATE_NOOP("opds", "Read");
constexpr auto SEARCH  = QT_TRANSLATE_NOOP("opds", "Search");
constexpr auto MORE    = QT_TRANSLATE_NOOP("opds", "more");
TR_DEF

constexpr auto FEED          = u"feed";
constexpr auto FEED_ID       = u"feed/id";
constexpr auto FEED_TITLE    = u"feed/title";
constexpr auto ENTRY         = u"feed/entry";
constexpr auto ENTRY_TITLE   = u"feed/entry/title";
constexpr auto ENTRY_LINK    = u"feed/entry/link";
constexpr auto ENTRY_CONTENT = u"feed/entry/content";
constexpr auto AUTHOR_NAME   = u"feed/entry/author/name";
constexpr auto AUTHOR_LINK   = u"feed/entry/author/uri";

constexpr auto MAX_WIDTH = 720;

using namespace Util;
using namespace Flibrary;

constexpr auto REVIEWS_DELIMITER = "###reviews###";

constexpr std::pair<const char*, const char*> CUSTOM_URL_SCHEMA[] {
	{  Loc::AUTHORS,  Loc::Authors },
    {   Loc::SERIES,   Loc::Series },
    {   Loc::GENRES,   Loc::Genres },
    { Loc::KEYWORDS, Loc::Keywords },
    {  Loc::ARCHIVE, Loc::Archives },
    {   Loc::GROUPS,   Loc::Groups },
};

QString ReduceSections(QString path)
{
	return path.replace(QRegularExpression("section(/section)+"), "section");
}

class AnnotationControllerStrategy final : public IAnnotationController::IStrategy
{
public:
	explicit AnnotationControllerStrategy(const ISettings& settings)
		: m_libRateStarSymbol { settings.Get(Constant::Settings::PREFER_LIB_RATE_STAR_SYMBOL_KEY, Constant::Settings::STAR_SYMBOL_DEFAULT) }
		, m_userRateStarSymbol { settings.Get(Constant::Settings::PREFER_USER_RATE_STAR_SYMBOL_KEY, Constant::Settings::STAR_SYMBOL_DEFAULT) }
	{
	}

private: // IAnnotationController::IUrlGenerator
	QString GenerateUrl(const char* type, const QString& id, const QString& str, bool) const override
	{
		if (str.isEmpty() || PszComparer {}(type, Constant::BOOK))
			return {};

		const auto* typeMapped = FindSecond(CUSTOM_URL_SCHEMA, type, nullptr, PszComparer {});
		if (!typeMapped)
			return str;

		return str.isEmpty() ? QString {} : QString("<a href=/web?%1=%2>%3</a>").arg(typeMapped, id, str);
	}

	QString GenerateLibRateStars(const int rate) const override
	{
		return QString { rate, m_libRateStarSymbol };
	}

	QString GenerateUserRateStars(const int rate) const override
	{
		return QString { rate, m_userRateStarSymbol };
	}

	QString GetReviewsDelimiter() const override
	{
		return REVIEWS_DELIMITER;
	}

private:
	const QChar m_libRateStarSymbol;
	const QChar m_userRateStarSymbol;
};

class AbstractParser : public SaxParser
{
	static std::unique_ptr<QBuffer> CreateStream()
	{
		auto stream = std::make_unique<QBuffer>();
		stream->open(QIODevice::WriteOnly);
		return stream;
	}

public:
	virtual QByteArray GetResult()
	{
		m_writer.reset();
		m_output->close();
		return m_output->buffer();
	}

protected:
	AbstractParser(QIODevice& stream, const IRequester::Parameters& parameters, const ICollectionProvider& collectionProvider)
		: SaxParser(stream)
		, m_collectionProvider { collectionProvider }
		, m_root { IRequester::GetParameter(parameters, ROOT) }
		, m_session { IRequester::GetParameter(parameters, SESSION) }
	{
		assert(!m_root.isEmpty());
	}

	virtual void WriteHttpHead()
	{
		auto home = m_root;
		if (!m_session.isEmpty())
			home.append("?session=").append(m_session);
		// clang-format off
		m_writer->WriteStartElement(u"html")
			.WriteStartElement(u"head")
				.WriteStartElement(u"style").WriteCharacters(QString("p {\n\t\t\t\tmax-width: %1px;\n\t\t\t} td {\n\t\t\t\tmax-width: %1px;\n\t\t\t} .leftimg {\n\t\t\t\tfloat:left; margin: 7px 7px 7px 0;\n\t\t\t} %2").arg(MAX_WIDTH).arg(GetStyle())).WriteEndElement()
				.WriteStartElement(u"title").WriteCharacters(QString(PRODUCT_ID)).WriteEndElement()
			.WriteEndElement()
			.WriteStartElement(u"body")
				.WriteStartElement(u"form").WriteAttribute(u"action", u"/web/search").WriteAttribute(u"method", u"GET")
					.WriteStartElement(u"p")
						.WriteStartElement(u"input").WriteAttribute(u"type", u"text").WriteAttribute(u"id", u"q").WriteAttribute(u"name", u"q").WriteAttribute(u"placeholder", Tr(SEARCH)).WriteAttribute(u"size", u"64").WriteEndElement()
					.WriteEndElement()
				.WriteEndElement()
				.WriteStartElement(u"a").WriteAttribute(u"href", home).WriteCharacters(Tr(HOME).arg(QChar{0x2302})).WriteEndElement()
		;
		for (const auto& collection : m_collectionProvider.GetCollections() | std::views::filter([this](const auto& item){ return item->id != m_collectionProvider.GetActiveCollectionId(); }))
		{
			auto url = QString("%1/collection?id=%2").arg(m_root, collection->id);
			if (!m_session.isEmpty())
				url.append("&session=").append(m_session);
			m_writer->WriteStartElement(u"a").WriteAttribute(u"href", url).WriteCharacters(collection->name).WriteEndElement();
		}
		// clang-format on
		WriteHead();
		m_writer->Guard(u"hr");
	}

private:
	virtual void WriteHead() = 0;

	virtual QString GetStyle() const
	{
		return "\n\t\t";
	}

protected:
	const ICollectionProvider&   m_collectionProvider;
	const QString                m_root;
	const QString                m_session;
	std::unique_ptr<QBuffer>     m_output { CreateStream() };
	PropagateConstPtr<XmlWriter> m_writer { std::make_unique<XmlWriter>(*m_output, XmlWriter::Options { .type = XmlWriter::Type::Html }) };
};

class ParserOpds : public AbstractParser
{
protected:
	ParserOpds(const IPostProcessCallback& callback, QIODevice& stream, const IRequester::Parameters& parameters, const ICollectionProvider& collectionProvider)
		: AbstractParser(stream, parameters, collectionProvider)
		, m_callback { callback }
	{
	}

protected:
	bool OnStartElement(QStringView /*name*/, const QStringView path, const XmlAttributes& attributes) override
	{
		using ParseElementFunction = bool (ParserOpds::*)(const XmlAttributes&);
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{ ENTRY, &ParserOpds::OnStartElementFeedEntry },
		};

		return Parse(*this, PARSERS, path, attributes);
	}

	bool OnCharacters(const QStringView path, const QStringView value) override
	{
		using ParseCharacterFunction = bool (ParserOpds::*)(const QString&);
		using ParseCharacterItem     = std::pair<const char16_t*, ParseCharacterFunction>;
		static constexpr ParseCharacterItem PARSERS[] {
			{       FEED_ID,       &ParserOpds::ParseFeedId },
			{    FEED_TITLE,    &ParserOpds::ParseFeedTitle },
			{   ENTRY_TITLE,   &ParserOpds::ParseEntryTitle },
			{ ENTRY_CONTENT, &ParserOpds::ParseEntryContent },
		};

		return Parse(*this, PARSERS, path, value.toString());
	}

	bool ParseEntryContent(const QString& value)
	{
		m_content = value;
		return true;
	}

	void WriteHeadOnce()
	{
		std::call_once(m_headWritten, [this] {
			WriteHttpHead();
		});
	}

private:
	bool ParseFeedId(const QString& value)
	{		
		m_feedId = std::move(value.split(':', Qt::SkipEmptyParts).back());
		return true;
	}

	bool ParseFeedTitle(const QString& value)
	{
		m_feedTitle = value;
		return true;
	}

	bool ParseEntryTitle(const QString& value)
	{
		m_title = value;
		return true;
	}

	bool OnStartElementFeedEntry(const XmlAttributes&)
	{
		WriteHeadOnce();
		return true;
	}

protected: // AbstractParser
	void WriteHead() override
	{
		m_writer->Guard(u"h1")->WriteCharacters(m_feedTitle);
	}

protected:
	const IPostProcessCallback& m_callback;

	QString m_feedId;
	QString m_feedTitle;

	QString m_title;
	QString m_content;

private:
	std::once_flag m_headWritten;
};

class ParserNavigation final : public ParserOpds
{
	struct CreateGuard
	{
	};

public:
	static std::unique_ptr<AbstractParser>
	Create(const IPostProcessCallback& callback, QIODevice& stream, const IRequester::Parameters& parameters, const ISettings&, const ICollectionProvider& collectionProvider)
	{
		return std::make_unique<ParserNavigation>(callback, stream, parameters, collectionProvider, CreateGuard {});
	}

public:
	ParserNavigation(const IPostProcessCallback& callback, QIODevice& stream, const IRequester::Parameters& parameters, const ICollectionProvider& collectionProvider, CreateGuard)
		: ParserOpds(callback, stream, parameters, collectionProvider)
	{
	}

private: // SaxParser
	bool OnStartElement(const QStringView name, const QStringView path, const XmlAttributes& attributes) override
	{
		const auto result = ParserOpds::OnStartElement(name, path, attributes);
		if (m_processed)
			return result;

		using ParseElementFunction = bool (ParserNavigation::*)(const XmlAttributes&);
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{ ENTRY_LINK, &ParserNavigation::OnStartElementEntryLink },
		};

		return Parse(*this, PARSERS, path, attributes);
	}

	bool OnEndElement(QStringView /*name*/, const QStringView path) override
	{
		using ParseElementFunction = bool (ParserNavigation::*)();
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{  FEED,  &ParserNavigation::OnEndElementFeed },
			{ ENTRY, &ParserNavigation::OnEndElementEntry },
		};

		return Parse(*this, PARSERS, path);
	}

private:
	void WriteHttpHead() override
	{
		AbstractParser::WriteHttpHead();
		WriteAuthorInfo();

		m_tableGuard = std::make_unique<XmlWriter::XmlNodeGuard>(*m_writer, u"table");
	}

	bool OnStartElementEntryLink(const XmlAttributes& attributes)
	{
		m_link = attributes.GetAttribute(u"href").toString();
		return true;
	}

	bool OnEndElementFeed()
	{
		WriteHeadOnce();
		m_tableGuard.reset();
		return true;
	}

	bool OnEndElementEntry()
	{
		auto tr = m_writer->Guard(u"tr");
		m_writer->Guard(u"td")->WriteStartElement(u"a").WriteAttribute(u"href", m_link).WriteCharacters(m_title).WriteEndElement();
		m_writer->Guard(u"td")->WriteCharacters(m_content);

		m_link.clear();
		m_title.clear();
		m_content.clear();

		return true;
	}

	void WriteAuthorInfo()
	{
		const auto [info, images] = m_callback.GetAuthorInfo(m_feedTitle);
		if (info.isEmpty())
			return;

		const auto                               table = m_writer->Guard(u"table");
		const auto                               tr    = m_writer->Guard(u"tr");
		const auto                               td    = m_writer->Guard(u"td");
		const auto                               p     = m_writer->Guard(u"p");
		std::unique_ptr<XmlWriter::XmlNodeGuard> imgGuard;
		if (!images.empty())
		{
			imgGuard = std::make_unique<XmlWriter::XmlNodeGuard>(*m_writer, u"img");
			m_writer->WriteAttribute(u"src", QString("data:image/jpeg;base64, %1").arg(images.front().toBase64())).WriteAttribute(u"class", u"leftimg").WriteAttribute(u"width", u"180");
		}
		if (const auto cutIndex = info.indexOf(QRegularExpression(R"(\s)"), 720); cutIndex < 0)
		{
			m_writer->CloseTag();
			m_output->write(info.toUtf8());
		}
		else
		{
			const auto infoBegin = info.first(cutIndex + 1);
			m_writer->CloseTag();
			m_output->write(infoBegin.toUtf8());
			if (info.size() > infoBegin.size())
			{
				const auto details = m_writer->Guard(u"details");
				m_writer->Guard(u"summary")->WriteCharacters(Tr(MORE));
				const auto pp = m_writer->Guard(u"p");
				m_writer->CloseTag();
				m_output->write(info.mid(infoBegin.size()).toUtf8());
			}
		}
	}

private:
	QString                                  m_link;
	std::unique_ptr<XmlWriter::XmlNodeGuard> m_tableGuard;
};

class ParserBookInfo final : public ParserOpds
{
	struct CreateGuard
	{
	};

	static QString CreateReadTemplate(const ISettings& settings)
	{
		auto       readTemplate = settings.Get(Constant::Settings::PREFER_OPDS_READ_URL_TEMPLATE, QString("/web/read?book=%1"));
		const auto host         = settings.Get(Constant::Settings::OPDS_HOST_KEY, Constant::Settings::OPDS_HOST_DEFAULT);
		const auto port         = settings.Get(Constant::Settings::OPDS_PORT_KEY, Constant::Settings::OPDS_PORT_DEFAULT);
		readTemplate.replace("%HTTP_HOST%", host);
		readTemplate.replace("%HTTP_PORT%", QString::number(port));
		return readTemplate;
	}

public:
	static std::unique_ptr<AbstractParser>
	Create(const IPostProcessCallback& callback, QIODevice& stream, const IRequester::Parameters& parameters, const ISettings& settings, const ICollectionProvider& collectionProvider)
	{
		return std::make_unique<ParserBookInfo>(callback, stream, parameters, settings, collectionProvider, CreateGuard {});
	}

public:
	ParserBookInfo(const IPostProcessCallback& callback, QIODevice& stream, const IRequester::Parameters& parameters, const ISettings& settings, const ICollectionProvider& collectionProvider, CreateGuard)
		: ParserOpds(callback, stream, parameters, collectionProvider)
		, m_readTemplate { CreateReadTemplate(settings) }
		, m_converters { [&] {
			const auto group = settings.CreateGroupSettings(INoSqlRequester::CONVERTERS_ROOT);
			return group->GetGroups() | std::views::transform([&](const QString& item) {
					   return group->Get(QString("%1/%2").arg(item, INoSqlRequester::CONVERTER_TITLE)).toString();
				   })
		         | std::ranges::to<QStringList>();
		}() }
	{
		m_converters.push_front(QString {});
	}

private: // SaxParser
	bool OnStartElement(const QStringView name, const QStringView path, const XmlAttributes& attributes) override
	{
		const auto result = ParserOpds::OnStartElement(name, path, attributes);
		if (m_processed)
			return result;

		using ParseElementFunction = bool (ParserBookInfo::*)(const XmlAttributes&);
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{ ENTRY_LINK, &ParserBookInfo::OnStartElementEntryLink },
		};

		return Parse(*this, PARSERS, path, attributes);
	}

	bool OnEndElement(QStringView /*name*/, const QStringView path) override
	{
		using ParseElementFunction = bool (ParserBookInfo::*)();
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{ FEED, &ParserBookInfo::OnEndElementFeed },
		};

		return Parse(*this, PARSERS, path);
	}

	bool OnCharacters(const QStringView path, const QStringView value) override
	{
		const auto result = ParserOpds::OnCharacters(path, value);
		if (m_processed)
			return result;

		using ParseCharacterFunction = bool (ParserBookInfo::*)(const QString&);
		using ParseCharacterItem     = std::pair<const char16_t*, ParseCharacterFunction>;
		static constexpr ParseCharacterItem PARSERS[] {
			{ ENTRY_CONTENT, &ParserBookInfo::ParseEntryContent },
			{   AUTHOR_NAME,   &ParserBookInfo::ParseAuthorName },
			{   AUTHOR_LINK,   &ParserBookInfo::ParseAuthorLink },
		};

		return Parse(*this, PARSERS, path, value.toString());
	}

private:
	bool OnStartElementEntryLink(const XmlAttributes& attributes)
	{
		const auto rel  = attributes.GetAttribute(u"rel");
		auto       href = attributes.GetAttribute(u"href");

		if (rel == "http://opds-spec.org/image")
			return m_coverLink = href.toString(), true;

		if (rel == "http://opds-spec.org/acquisition")
		{
			if (const auto type = attributes.GetAttribute(u"type"); type.startsWith(u"application/"))
				(type.endsWith(u"+zip") ? m_downloadLinkZip : m_downloadLinkFb2) = href.toString();
			return true;
		}

		return true;
	}

	bool OnEndElementFeed()
	{
		AbstractParser::WriteHttpHead();
		{
			const auto contents = m_content.split(REVIEWS_DELIMITER);
			{
				auto table = m_writer->Guard(u"table"), tr = m_writer->Guard(u"tr");
				if (!m_coverLink.isEmpty())
				{
					auto td = m_writer->Guard(u"td");
					td->WriteAttribute(u"style", u"vertical-align: top;").Guard(u"img")->WriteAttribute(u"src", m_coverLink).WriteAttribute(u"width", u"360");
				}

				auto ts = m_writer->Guard(u"td");
				m_writer->WriteAttribute(u"style", u"vertical-align: bottom; padding-left: 7px;").CloseTag();

				m_output->write(contents.front().toUtf8());
				if (QFileInfo(m_callback.GetFileName(m_feedId)).suffix().toLower() == "fb2")
					m_writer->Guard(u"a")
						->WriteAttribute(u"href", m_readTemplate.arg(m_feedId))
						.WriteCharacters(Tr(READ))
						.WriteStartElement(u"br")
						.WriteEndElement()
						.WriteStartElement(u"br")
						.WriteEndElement();

				{
					auto       linkTable  = m_writer->Guard(u"table");
					const auto createLink = [&](const QString& url, const QFileInfo& fileInfo, const bool isZip, const QString& profile) {
						if (url.isEmpty())
							return;

						const auto fileName = isZip ? fileInfo.fileName() + ".zip" : fileInfo.fileName();
						auto       href     = QString("%1").arg(url);
						if (!profile.isEmpty())
							href.append(QString("?%1=%2").arg(INoSqlRequester::CONVERTER_PROFILE, profile));
						m_writer->Guard(u"td");
						m_writer->Guard(u"a")->WriteAttribute(u"href", href).WriteAttribute(u"download", fileName).WriteCharacters(fileName);
					};

					const auto createLinks = [&](const QFileInfo& fileInfo, const QString& profile) {
						m_writer->Guard(u"tr");
						createLink(m_downloadLinkFb2, fileInfo, false, profile);
						createLink(m_downloadLinkZip, fileInfo, true, profile);
					};

					for (const auto& converter : m_converters)
					{
						const auto      fileName = m_callback.GetFileName(m_feedId, converter);
						const QFileInfo fileInfo(fileName);
						createLinks(fileInfo, converter);
					}
				}
			}
			if (contents.size() > 1)
				m_output->write(contents.back().toUtf8());
		}

		return true;
	}

	bool ParseAuthorName(const QString& value)
	{
		m_authors.emplace_back(value, QString {});
		return true;
	}

	bool ParseAuthorLink(const QString& value)
	{
		assert(!m_authors.empty() && m_authors.back().second.isEmpty());
		m_authors.back().second = value;
		return true;
	}

private: // AbstractParser
	void WriteHttpHead() override
	{
	}

	void WriteHead() override
	{
		{
			auto h2 = m_writer->Guard(u"h2");
			for (int n = 0; const auto& [name, link] : m_authors | std::views::filter([](const auto& item) {
														   return !item.first.isEmpty() && !item.second.isEmpty();
													   }))
			{
				if (++n != 1)
					m_output->write(", ");
				m_writer->Guard(u"a")->WriteAttribute(u"href", link).WriteCharacters(name);
			}
		}
		ParserOpds::WriteHead();
	}

private:
	const QString                            m_readTemplate;
	std::vector<std::pair<QString, QString>> m_authors;
	QString                                  m_downloadLinkFb2;
	QString                                  m_downloadLinkZip;
	QString                                  m_coverLink;
	QStringList                              m_converters;
};

class ParserFb2 final : public AbstractParser
{
	struct CreateGuard
	{
	};

	struct Link
	{
		QString href;
		QString type;
	};

	struct Binary
	{
		QString id;
		QString type;
		QString body;
	};

	static constexpr auto FICTION_BOOK                 = u"FictionBook";
	static constexpr auto AUTHOR                       = u"FictionBook/description/title-info/author";
	static constexpr auto AUTHOR_FIRST_NAME            = u"FictionBook/description/title-info/author/first-name";
	static constexpr auto AUTHOR_LAST_NAME             = u"FictionBook/description/title-info/author/last-name";
	static constexpr auto AUTHOR_MIDDLE_NAME           = u"FictionBook/description/title-info/author/middle-name";
	static constexpr auto BOOK_TITLE                   = u"FictionBook/description/title-info/book-title";
	static constexpr auto BODY                         = u"FictionBook/body";
	static constexpr auto BODY_TITLE                   = u"FictionBook/body/title";
	static constexpr auto BODY_TITLE_P                 = u"FictionBook/body/title/p";
	static constexpr auto BODY_TITLE_P_STRONG          = u"FictionBook/body/title/p/strong";
	static constexpr auto EPIGRAPH                     = u"FictionBook/body/epigraph";
	static constexpr auto EPIGRAPH_P                   = u"FictionBook/body/epigraph/p";
	static constexpr auto EPIGRAPH_TEXT_AUTHOR         = u"FictionBook/body/epigraph/text-author";
	static constexpr auto SECTION                      = u"FictionBook/body/section";
	static constexpr auto SECTION_TITLE                = u"FictionBook/body/section/title";
	static constexpr auto SECTION_TITLE_P              = u"FictionBook/body/section/title/p";
	static constexpr auto SECTION_EPIGRAPH             = u"FictionBook/body/section/epigraph";
	static constexpr auto SECTION_EPIGRAPH_P           = u"FictionBook/body/section/epigraph/p";
	static constexpr auto SECTION_EPIGRAPH_TEXT_AUTHOR = u"FictionBook/body/section/epigraph/text-author";
	static constexpr auto BINARY                       = u"FictionBook/binary";

	static constexpr auto EMPTY_LINE = "empty-line";
	static constexpr auto A          = "a";
	static constexpr auto POEM       = "poem";
	static constexpr auto STANZA     = "stanza";
	static constexpr auto P          = "p";
	static constexpr auto V          = "v";
	static constexpr auto NOTE       = "note";
	static constexpr auto NOTES      = "notes";
	static constexpr auto EMPHASIS   = "emphasis";
	static constexpr auto IMAGE      = "image";

public:
	static std::unique_ptr<AbstractParser> Create(const IPostProcessCallback&, QIODevice& stream, const IRequester::Parameters& parameters, const ISettings&, const ICollectionProvider& collectionProvider)
	{
		assert(parameters.size() > 1);
		return std::make_unique<ParserFb2>(stream, parameters, collectionProvider, CreateGuard {});
	}

public:
	ParserFb2(QIODevice& stream, const IRequester::Parameters& parameters, const ICollectionProvider& collectionProvider, CreateGuard)
		: AbstractParser(stream, parameters, collectionProvider)
		, m_bookId { IRequester::GetParameter(parameters, "book") }
	{
	}

private: // SaxParser
	bool OnStartElement(const QStringView name, const QStringView pathSrc, const XmlAttributes& attributes) override
	{
		if (name == P && m_body)
			return (m_stream << "<p>"), true;

		if (name == EMPTY_LINE || name == STANZA)
			return (m_stream << "<br/>"), true;

		if (name == A)
			return (m_link = std::make_unique<Link>(attributes.GetAttribute(QString("%1:href").arg(m_linkNs)).toString(), attributes.GetAttribute(u"type").toString())), true;

		if (name == POEM)
			return (m_poem = true), true;

		if (name == EMPHASIS)
			return (m_stream << "<i>"), true;

		if (name == IMAGE && m_body)
			return (m_stream << QString(R"(<img src="#%1"/>)").arg(attributes.GetAttribute(QString("%1:href").arg(m_linkNs)).mid(1))), true;

		if (name == V && m_poem)
			return (m_stream << R"(<div class="poem">)"), true;

		const auto path = ReduceSections(pathSrc.toString());

		using ParseElementFunction = bool (ParserFb2::*)(const XmlAttributes&);
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{ FICTION_BOOK, &ParserFb2::OnStartElementFictionBook },
            {       AUTHOR,      &ParserFb2::OnStartElementAuthor },
            {         BODY,        &ParserFb2::OnStartElementBody },
			{      SECTION,     &ParserFb2::OnStartElementSection },
            {       BINARY,      &ParserFb2::OnStartElementBinary },
		};

		return Parse(*this, PARSERS, path, attributes);
	}

	bool OnEndElement(const QStringView name, const QStringView pathSrc) override
	{
		if (name == P && m_body)
			return (m_stream << "</p>"), true;

		if (name == A)
			return m_link.reset(), true;

		if (name == POEM)
			return (m_stream << "<br/>\n"), (m_poem = false), true;

		if (name == EMPHASIS)
			return (m_stream << "</i>"), true;

		if (name == V && m_poem)
			return (m_stream << "</div>\n"), true;

		const auto path            = ReduceSections(pathSrc.toString());
		using ParseElementFunction = bool (ParserFb2::*)();
		using ParseElementItem     = std::pair<const char16_t*, ParseElementFunction>;
		static constexpr ParseElementItem PARSERS[] {
			{  FICTION_BOOK,  &ParserFb2::OnEndElementFictionBook },
			{        AUTHOR,       &ParserFb2::OnEndElementAuthor },
			{          BODY,         &ParserFb2::OnEndElementBody },
			{ SECTION_TITLE, &ParserFb2::OnEndElementSectionTitle },
		};

		return Parse(*this, PARSERS, path);
	}

	bool OnCharacters(const QStringView pathSrc, const QStringView value) override
	{
		const auto path              = ReduceSections(pathSrc.toString());
		using ParseCharacterFunction = bool (ParserFb2::*)(const QString&);
		using ParseCharacterItem     = std::pair<const char16_t*, ParseCharacterFunction>;
		static constexpr ParseCharacterItem PARSERS[] {
			{            AUTHOR_FIRST_NAME,    &ParserFb2::ParseAuthorFirstName },
			{           AUTHOR_MIDDLE_NAME,   &ParserFb2::ParseAuthorMiddleName },
			{             AUTHOR_LAST_NAME,     &ParserFb2::ParseAuthorLastName },
			{                   BOOK_TITLE,          &ParserFb2::ParseBookTitle },
			{                   BODY_TITLE,          &ParserFb2::ParseBodyTitle },
			{                 BODY_TITLE_P,          &ParserFb2::ParseBodyTitle },
			{          BODY_TITLE_P_STRONG,          &ParserFb2::ParseBodyTitle },
			{                     EPIGRAPH,           &ParserFb2::ParseEpigraph },
			{                   EPIGRAPH_P,           &ParserFb2::ParseEpigraph },
			{             SECTION_EPIGRAPH,           &ParserFb2::ParseEpigraph },
			{           SECTION_EPIGRAPH_P,           &ParserFb2::ParseEpigraph },
			{         EPIGRAPH_TEXT_AUTHOR, &ParserFb2::ParseEpigraphTextAuthor },
			{ SECTION_EPIGRAPH_TEXT_AUTHOR, &ParserFb2::ParseEpigraphTextAuthor },
			{                SECTION_TITLE,       &ParserFb2::ParseSectionTitle },
			{              SECTION_TITLE_P,       &ParserFb2::ParseSectionTitle },
			{                       BINARY,             &ParserFb2::ParseBinary },
		};

		const auto valueStr = value.toString();
		const auto result   = Parse(*this, PARSERS, path, valueStr);
		return m_processed || !m_body ? result : ProcessUnparsedCharacters(path, valueStr);
	}

private: // AbstractParser
	QByteArray GetResult() override
	{
		auto result = AbstractParser::GetResult();

		for (const auto& [id, type, body] : m_binary)
			result.replace(QString(R"(<img src="#%1"/>)").arg(id).toUtf8(), QString(R"(<img src="data:%1;base64, %2"/>)").arg(type, body).toUtf8());

		return result;
	}

private:
	bool OnStartElementFictionBook(const XmlAttributes& attributes)
	{
		for (size_t i = 0, sz = attributes.GetCount(); i < sz; ++i)
			if (attributes.GetValue(i) == "http://www.w3.org/1999/xlink")
			{
				m_linkNs = attributes.GetName(i).mid(6).toString();
				break;
			}
		return true;
	}

	bool OnStartElementAuthor(const XmlAttributes&)
	{
		m_author.clear();
		m_author << "" << "" << "";
		return true;
	}

	bool OnStartElementBody(const XmlAttributes& attributes)
	{
		m_body     = true;
		m_bodyName = attributes.GetAttribute(u"name").toString();
		if (!m_bodyName.isEmpty())
			return true;

		WriteHttpHead();
		return true;
	}

	bool OnStartElementSection(const XmlAttributes& attributes)
	{
		m_sectionId = attributes.GetAttribute(u"id").toString();
		return true;
	}

	bool OnStartElementBinary(const XmlAttributes& attributes)
	{
		m_binary.emplace_back(attributes.GetAttribute(u"id").toString(), attributes.GetAttribute(u"content-type").toString());
		return true;
	}

	bool OnEndElementFictionBook()
	{
		m_stream << "</body>\n</html>\n";
		return true;
	}

	bool OnEndElementAuthor()
	{
		m_authors << m_author.join(' ').split(' ', Qt::SkipEmptyParts).join(' ');
		return true;
	}

	bool OnEndElementBody()
	{
		m_body = false;
		m_bodyName.clear();
		return true;
	}

	bool OnEndElementSectionTitle()
	{
		if (m_bodyName.isEmpty())
			return true;

		if (m_bodyName == NOTES)
		{
			m_stream << QString(R"(<a id="%1">%2</a>)").arg(m_sectionId, m_sectionTitle);
			return true;
		}

		return true;
	}

	bool ParseAuthorFirstName(const QString& value)
	{
		m_author[0] = value;
		return true;
	}

	bool ParseAuthorMiddleName(const QString& value)
	{
		m_author[1] = value;
		return true;
	}

	bool ParseAuthorLastName(const QString& value)
	{
		m_author[2] = value;
		return true;
	}

	bool ParseBookTitle(const QString& value)
	{
		m_bookTitle = value;
		return true;
	}

	bool ParseBodyTitle(const QString& value)
	{
		if (!m_bodyName.isEmpty())
			m_stream << QString("<h3>%1</h3>\n").arg(value);
		else if (m_bookTitle.isEmpty())
			m_bookTitle = value;
		return true;
	}

	bool ParseEpigraph(const QString& value)
	{
		m_stream << QString(
						R"(<p class="epigraph">%1</p>)"
						"\n"
		)
						.arg(value);
		return true;
	}

	bool ParseEpigraphTextAuthor(const QString& value)
	{
		m_stream << QString(
						R"(<p class="epigraph_text_author">%1</p>)"
						"\n"
		)
						.arg(value);
		return true;
	}

	bool ParseSectionTitle(const QString& value)
	{
		m_sectionTitle = value;
		if (m_bodyName.isEmpty())
			return (m_stream << QString("<h3>%1</h3>\n").arg(value)), true;

		return true;
	}

	bool ParseBinary(const QString& value)
	{
		m_binary.back().body = value;
		return true;
	}

	bool ProcessUnparsedCharacters(const QString& /*path*/, const QString& value)
	{
		if (m_link)
		{
			const auto linkGuard = m_link->type == NOTE ? std::make_unique<ScopedCall>(
															  [&] {
																  m_stream << "<sup>";
															  },
															  [&] {
																  m_stream << "</sup>";
															  }
														  )
			                                            : std::unique_ptr<ScopedCall> {};
			m_stream << QString(R"(<a href="%1">%2</a>)").arg(m_link->href, value);
			return true;
		}

		m_stream << value;
		return true;
	}

private: // AbstractParser
	void WriteHead() override
	{
		m_writer->Guard(u"h2")->WriteCharacters(m_authors.join(", "));
		m_writer->Guard(u"h1")->WriteCharacters(m_bookTitle);
	}

	QString GetStyle() const override
	{
		constexpr auto style = R"(
			.epigraph {
				margin-left: %2px;
				max-width: %2px;
				font-style: italic;
				text-align: end;
			}
			.epigraph_text_author {
				text-align: end;
			}
			.poem {
				max-width: %1px;
				text-align: center;
			}
		)";

		return QString(style).arg(MAX_WIDTH).arg(MAX_WIDTH / 2);
	}

private:
	QTextStream m_stream { m_output.get() };

	const QString         m_bookId;
	QStringList           m_author;
	QStringList           m_authors;
	bool                  m_body { false };
	QString               m_bodyName;
	QString               m_bookTitle;
	QString               m_sectionId;
	QString               m_sectionTitle;
	QString               m_linkNs;
	std::unique_ptr<Link> m_link;
	bool                  m_poem { false };
	std::vector<Binary>   m_binary;
};

constexpr std::pair<ContentType, std::unique_ptr<AbstractParser> (*)(const IPostProcessCallback&, QIODevice&, const IRequester::Parameters&, const ISettings&, const ICollectionProvider&)> PARSER_CREATORS[] {
	{ ContentType::BookInfo, &ParserBookInfo::Create },
	{ ContentType::BookText,      &ParserFb2::Create },
};

} // namespace

QByteArray PostProcess_web(
	const IPostProcessCallback&   callback,
	QIODevice&                    stream,
	const ContentType             contentType,
	const IRequester::Parameters& parameters,
	const ISettings&              settings,
	const ICollectionProvider&    collectionProvider
)
{
	const auto parserCreator = FindSecond(PARSER_CREATORS, contentType, &ParserNavigation::Create);
	const auto parser        = parserCreator(callback, stream, parameters, settings, collectionProvider);
	parser->Parse();
	return parser->GetResult();
}

std::unique_ptr<IAnnotationController::IStrategy> CreateAnnotationControllerStrategy_web(const ISettings& settings)
{
	return std::make_unique<AnnotationControllerStrategy>(settings);
}

} // namespace HomeCompa::Opds
