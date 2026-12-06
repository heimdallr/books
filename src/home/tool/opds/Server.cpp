#include "Server.h"

#include <QHttpServer>
#include <QLocalServer>
#include <QLocalSocket>
#include <QReadWriteLock>
#include <QTcpServer>
#include <QtConcurrent>

#include "fnd/FindPair.h"
#include "fnd/ISettings.h"
#include "fnd/ScopedCall.h"
#include "fnd/StrUtil.h"

#include "interface/IReactAppRequester.h"
#include "interface/IRequester.h"
#include "interface/constants/ProductConstant.h"
#include "interface/constants/SettingsConstant.h"
#include "interface/localization.h"

#include "util/hash.h"

#include "Constant.h"
#include "log.h"
#include "root.h"
#include "zip.h"

using namespace HomeCompa;
using namespace Opds;

namespace {

constexpr auto ARG        = "<arg>";
constexpr auto FAVICON    = "/favicon.ico";
constexpr auto OPENSEARCH = "/opds/opensearch";

constexpr auto GET_BOOKS_API                   = "/main/getBooks/%1";
constexpr auto GET_BOOKS_API_ASSETS            = "/assets/%1";
constexpr auto GET_BOOKS_API_COVER             = "/Images/covers/%1";
constexpr auto GET_BOOKS_API_BOOK_DATA         = "/Images/fb2/%1";
constexpr auto GET_BOOKS_API_BOOK_ZIP          = "/Images/zip/%1";
constexpr auto GET_BOOKS_API_BOOK_DATA_COMPACT = "/Images/fb2compact/%1";
constexpr auto SET_CURRENT_COLLECTION          = "collection";

const auto AUTH_REQUIRED = "Authentication required";

#define OPDS_REQUEST_ROOT_ITEM(NAME) constexpr auto NAME = "/" #NAME;
OPDS_REQUEST_ROOT_ITEMS_X_MACRO
#undef OPDS_REQUEST_ROOT_ITEM

bool ConstantTimeEquals(const QString& lhs, const QString& rhs)
{
	const auto a = lhs.toUtf8();
	const auto b = rhs.toUtf8();
	if (a.size() != b.size())
		return false;

	auto zipped = std::views::zip(a, b);
	return std::accumulate(std::cbegin(zipped), std::cend(zipped), true, [](const bool init, const auto& item) {
		return (std::get<0>(item) == std::get<1>(item)) && init;
	});
}

bool AuthCheckerStub(const QString& expected, const QByteArray& received)
{
	return ConstantTimeEquals(Util::GetSaltedHash(QString::fromUtf8(received)), expected);
}

bool AuthCheckerSimple(const QString& expected, const QByteArray& received)
{
	const auto decoded = QString::fromUtf8(QByteArray::fromBase64(received));
	return ConstantTimeEquals(Util::GetSaltedHash(decoded), expected);
}

bool AuthCheckerBasic(const QString& expected, const QByteArray& received)
{
	auto receivedStr = QString::fromUtf8(received);
	if (!receivedStr.startsWith("basic", Qt::CaseInsensitive))
		return false;

	receivedStr = receivedStr.last(receivedStr.length() - 5).simplified();
	return AuthCheckerSimple(expected, receivedStr.toUtf8());
}

using AuthChecker = bool (*)(const QString& expected, const QByteArray& received);

constexpr AuthChecker AUTH_CHECKERS[] {
	&AuthCheckerStub,
	&AuthCheckerSimple,
	&AuthCheckerBasic,
};

void ReplaceOrAppendHeader(QHttpServerResponse& response, const QHttpHeaders::WellKnownHeader key, const QString& value)
{
	auto                        h  = response.headers();
	[[maybe_unused]] const auto ok = h.replaceOrAppend(key, value);
	assert(ok);
	response.setHeaders(std::move(h));
}

void ReplaceOrAppendHeader(QHttpServerResponse& response, const QString& key, const QString& value)
{
	auto                        h  = response.headers();
	[[maybe_unused]] const auto ok = h.replaceOrAppend(key, value);
	assert(ok);
	response.setHeaders(std::move(h));
}

enum class MessageType
{
	Atom,
	Read,
};

constexpr const char* ROOTS[] { opds, web };

constexpr const char* CONTENT_TYPES[][std::size(ROOTS)] {
	{ "application/atom+xml; charset=utf-8", "text/html; charset=utf-8" },
	{                               nullptr, "text/html; charset=utf-8" },
};

void SetContentType(QHttpServerResponse& response, const QString& root, const MessageType type)
{
	const auto  rootIndex   = std::distance(std::begin(ROOTS), std::ranges::find_if(ROOTS, [root = root.toStdString()](const char* item) {
											 return root == item;
											}));
	const auto* contentType = CONTENT_TYPES[static_cast<size_t>(type)][rootIndex];
	assert(contentType);
	ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentType, contentType);
}

QHttpServerResponse EncodeContent(const QByteArray& src, const QString& acceptEncoding)
{
	if (!acceptEncoding.contains("gzip"))
		return QHttpServerResponse { src };

	QByteArray zipped;
	{
		QBuffer          stream(&zipped);
		const ScopedCall streamGuard(
			[&] {
				stream.open(QIODevice::WriteOnly);
			},
			[&] {
				stream.close();
			}
		);
		Zip zip(stream, Zip::Format::GZip);
		zip.SetProperty(Zip::PropertyId::CompressionMethod, QVariant::fromValue(Zip::CompressionMethod::Deflate));
		zip.SetProperty(Zip::PropertyId::CompressionLevel, QVariant::fromValue(Zip::CompressionLevel::Fast));
		auto zipFiles = Zip::CreateZipFileController();
		zipFiles->AddFile("file", src);
		zip.Write(*zipFiles);
	}

	QHttpServerResponse result { zipped };
	ReplaceOrAppendHeader(result, QHttpHeaders::WellKnownHeader::ContentEncoding, "gzip");
	return result;
}

std::optional<QHttpServerResponse> FromFile(
	const QString&                               fileName,
	const QString&                               acceptEncoding,
	const QString&                               contentType,
	const std::function<QByteArray(QByteArray)>& dataUpdater = [](QByteArray data) {
		return data;
	}
)
{
	QFile file(fileName);
	if (!file.exists())
	{
		PLOGE << fileName << " - not exists";
		return std::nullopt;
	}

	const auto ok = file.open(QIODevice::ReadOnly);
	if (!ok)
	{
		PLOGE << fileName << " - cannot open";
		return std::nullopt;
	}

	QHttpServerResponse response(EncodeContent(dataUpdater(file.readAll()), acceptEncoding));
	ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentType, contentType);
	return response;
}

std::optional<QHttpServerResponse> FromWebsite(
	const QString&                               fileName,
	const QString&                               acceptEncoding,
	const std::function<QByteArray(QByteArray)>& dataUpdater = [](QByteArray data) {
		return data;
	}
)
{
	static constexpr std::pair<const char*, const char*> types[] {
		{ "html", "text/html; charset=utf-8" },
		{   "js",          "text/javascript" },
		{  "css",                 "text/css" },
	};
	const auto* contentType = FindSecond(types, QFileInfo(fileName).suffix().toStdString().data(), PszComparer {});
	return FromFile(QString("%1/ReactApp/%2").arg(QCoreApplication::applicationDirPath(), fileName), acceptEncoding, contentType, dataUpdater);
}

QString GetAcceptEncoding(const QHttpServerRequest& request)
{
	return QString::fromUtf8(request.headers().value(QHttpHeaders::WellKnownHeader::AcceptEncoding));
}

template <typename T>
T GetParameters(const QHttpServerRequest& request)
{
	T result;
	std::ranges::transform(request.query().queryItems(QUrl::FullyDecoded), std::inserter(result, result.end()), [](const auto& item) {
		return std::make_pair(item.first, item.second);
	});
	return result;
}

auto Authenticate()
{
	return QtConcurrent::run([] {
		QHttpServerResponse response { AUTH_REQUIRED, QHttpServerResponder::StatusCode::Unauthorized };
		auto                h = response.headers();
		h.append(QHttpHeaders::WellKnownHeader::WWWAuthenticate, R"(Basic realm="Restricted Area")");
		response.setHeaders(std::move(h));
		return response;
	});
}

class FilteredTcpServer final : public QTcpServer
{
public:
	explicit FilteredTcpServer(QObject* parent = nullptr)
		: QTcpServer(parent)
	{
	}

	void Ban(QString address)
	{
		PLOGI << address << " added to ban list";
		QTimer::singleShot(std::chrono::minutes(1), this, [this, address] {
			m_banned.erase(address);
		});

		const auto [first, last] = m_sockets.equal_range(address);
		const auto toAbort       = std::ranges::subrange(first, last) | std::views::values | std::ranges::to<std::vector>();
		for (auto* socket : toAbort)
			socket->abort();

		m_banned.emplace(std::move(address));
	}

private: // QTcpServer
	void incomingConnection(const qintptr socketDescriptor) override
	{
		auto* socket = new QTcpSocket(this);
		socket->setSocketDescriptor(socketDescriptor);

		auto address = socket->peerAddress().toString();
		if (m_banned.contains(address))
		{
			socket->deleteLater();
			PLOGI << address << " rejected";
			return;
		}

		PLOGI << address << " connected";
		addPendingConnection(socket);
		connect(socket, &QTcpSocket::disconnected, this, [this, address, socket] {
			for (auto [it, end] = m_sockets.equal_range(address); it != end; ++it)
				if (it->second == socket)
					return (void)m_sockets.erase(it);
		});
		m_sockets.emplace(std::move(address), socket);
	}

private:
	std::unordered_multimap<QString, QTcpSocket*> m_sockets;
	std::unordered_set<QString>                   m_banned;
};

} // namespace

class Server::Impl : public QObject
{
	using AuthorizationAllowFunctor = std::function<QHttpServerResponse(IRequester::Parameters&, const QString&)>;
	using ExclusivePreparer         = std::function<void(IRequester::Parameters&)>;

public:
	Impl(
		std::shared_ptr<const ISettings>                 settings,
		std::shared_ptr<const IRequester>                requester,
		std::shared_ptr<const IReactAppRequester>        reactAppRequester,
		std::shared_ptr<const INoSqlRequester>           noSqlRequester,
		std::shared_ptr<Flibrary::ICollectionController> collectionController
	)
		: m_settings { std::move(settings) }
		, m_requester { std::move(requester) }
		, m_reactAppRequester { std::move(reactAppRequester) }
		, m_noSqlRequester { std::move(noSqlRequester) }
		, m_collectionController { std::move(collectionController) }
	{
		const auto host = [this]() -> QHostAddress {
			const auto address = m_settings->Get(Flibrary::Constant::Settings::OPDS_HOST_KEY, Flibrary::Constant::Settings::OPDS_HOST_DEFAULT);
			return address == Flibrary::Constant::Settings::OPDS_HOST_DEFAULT ? QHostAddress::Any : QHostAddress { address };
		}();
		InitHttp(host, static_cast<uint16_t>(m_settings->Get(Flibrary::Constant::Settings::OPDS_PORT_KEY, Flibrary::Constant::Settings::OPDS_PORT_DEFAULT)));

		if (const auto tmpFile = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(Flibrary::Constant::OPDS_SERVER_NAME); QFile::exists(tmpFile) && !QFile::remove(tmpFile))
			throw std::runtime_error(std::format("Cannot remove local server temporary file: {}", tmpFile));

		if (!m_localServer.listen(Flibrary::Constant::OPDS_SERVER_NAME))
			throw std::runtime_error(std::format("Cannot listen pipe {}", Flibrary::Constant::OPDS_SERVER_NAME));

		connect(&m_localServer, &QLocalServer::newConnection, [this] {
			auto* socket = m_localServer.nextPendingConnection();
			connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
			connect(socket, &QIODevice::readyRead, [socket] {
				const auto data = socket->readAll();
#ifndef NDEBUG
				PLOGD << data << " received";
#endif
				if (data.compare(Flibrary::Constant::OPDS_SERVER_COMMAND_STOP) == 0)
					return QCoreApplication::exit(0);

				if (data.compare(Flibrary::Constant::OPDS_SERVER_COMMAND_RESTART) == 0)
					return QCoreApplication::exit(Global::RESTART_APP);
			});
		});
	}

private:
	using BookGetter = std::pair<QString, QByteArray> (INoSqlRequester::*)(const QString& bookId, bool restoreImages, const IRequester::Parameters& parameters) const;

	auto GetBook(const QHttpServerRequest& request, BookGetter getter, QString value, const bool restoreImages, const bool encode) const
	{
		return Authorization(request, request.url().path(), [this, getter, value = std::move(value), restoreImages, encode](IRequester::Parameters& parameters, const QString& acceptEncoding) {
			auto [fileName, body] = std::invoke(getter, *m_noSqlRequester, std::cref(value), restoreImages, parameters);
			auto response         = EncodeContent(body, encode ? acceptEncoding : QString {});
			ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentType, QString("application/%1").arg(QFileInfo(fileName).suffix()));
			ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentDisposition, QString(R"(attachment; filename="%1")").arg(QUrl::toPercentEncoding(fileName)));
			ReplaceOrAppendHeader(response, "content-description", "File Transfer");
			ReplaceOrAppendHeader(response, "content-transfer-encoding", "binary");
			return response;
		});
	}

	void InitHttp(const QHostAddress& host, const uint16_t port)
	{
		m_tcpServer = new FilteredTcpServer(this);
		if (!m_tcpServer->listen(host, port) || !m_server.bind(m_tcpServer.get()))
			throw std::runtime_error(std::format("Cannot listen port {}", port));

		PLOGD << "Listening " << m_tcpServer->serverAddress().toString() << ":" << port;

		m_server.addAfterRequestHandler(&m_server, [](const QHttpServerRequest& request, QHttpServerResponse& resp) {
			const auto log = QString("%1 requests %2%3").arg(request.remoteAddress().toString(), request.url().path(), request.query().isEmpty() ? "" : QString("?%1").arg(request.query().toString()));
			PLOGD << log;

			ReplaceOrAppendHeader(resp, QHttpHeaders::WellKnownHeader::Server, "FLibrary HTTP Server");
			ReplaceOrAppendHeader(resp, QHttpHeaders::WellKnownHeader::Date, QDateTime::currentDateTime().toUTC().toString("ddd, dd MMM yyyy hh:mm:ss") + " GMT");
			ReplaceOrAppendHeader(resp, QHttpHeaders::WellKnownHeader::Connection, "keep-alive");
			ReplaceOrAppendHeader(resp, QHttpHeaders::WellKnownHeader::KeepAlive, "timeout=5");
		});

		m_server.setMissingHandler(this, &Impl::MissingHandler);
		Route(port);
	}

	void MissingHandler(const QHttpServerRequest& request, QHttpServerResponder&)
	{
		m_tcpServer->Ban(request.remoteAddress().toString());
	}

	void Route(const uint16_t port)
	{
		m_server.route(FAVICON, [] {
			return QtConcurrent::run([] {
				auto response = *FromFile(":/icons/main.ico", "", "image/x-icon");
				ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentType, "image/x-icon");
				ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::CacheControl, "public, max-age=0");
				return response;
			});
		});

		std::vector<QString> roots;

		if (m_settings->Get(Flibrary::Constant::Settings::OPDS_OPDS_ENABLED, true))
			roots.emplace_back(opds);

		if (m_settings->Get(Flibrary::Constant::Settings::OPDS_WEB_ENABLED, true))
			roots.emplace_back(web);

		m_server.route(OPENSEARCH, [port](const QHttpServerRequest& request) {
			QUrl searchUrl = request.url();
			if (searchUrl.scheme().isEmpty())
				searchUrl.setScheme("http");
			if (searchUrl.port() < 0)
				searchUrl.setPort(port);
			searchUrl.setPath(QString("%1/search").arg(opds));
			searchUrl.setQuery(QString {});
			searchUrl.setFragment(QString {});
			return QString(R"(<Url type="application/atom+xml;profile=opds-catalog" xmlns:atom="http://www.w3.org/2005/Atom" template="%1?q={searchTerms}" />)").arg(searchUrl.toString(QUrl::RemoveUserInfo));
		});

		bool exists = !roots.empty();

		for (const auto& root : roots)
			RouteWithRoot(root);

		if (m_settings->Get(Flibrary::Constant::Settings::OPDS_REACT_APP_ENABLED, true))
		{
			RouteReactApp();
			exists = true;
		}

		if (exists)
			RouteGetBook();
	}

	void RouteWithRoot(const QString& root)
	{
		using Invoker = QByteArray (IRequester::*)(const QString&, const IRequester::Parameters&) const;
		static constexpr std::tuple<const char* /*path*/, Invoker> descriptions[] {
#define OPDS_INVOKER_ITEM(NAME) { #NAME, &IRequester::Get##NAME },
			OPDS_NAVIGATION_ITEMS_X_MACRO OPDS_ADDITIONAL_ITEMS_X_MACRO
#undef OPDS_INVOKER_ITEM
			{ nullptr, &IRequester::GetRoot },
			{ "search", &IRequester::Search },
			{ "History", &IRequester::GetHistory },
			{ "read", &IRequester::GetBookText },
		};

		const auto route = [&](const char* path, const Invoker invoker, ExclusivePreparer exclusive) {
			const auto pathPattern = QString("%1%2").arg(root).arg(path ? QString("/%1").arg(path) : QString {});
			m_server.route(pathPattern, [this, root, invoker, exclusive = std::move(exclusive)](const QHttpServerRequest& request) {
				PLOGD << request.query().toString();
				return Authorization(
					request,
					web,
					[this, root, invoker](IRequester::Parameters& parameters, const QString& acceptEncoding) {
						auto response = EncodeContent(std::invoke(invoker, *m_requester, std::cref(root), std::cref(parameters)), acceptEncoding);
						SetContentType(response, root, MessageType::Atom);
						return response;
					},
					exclusive
				);
			});
		};

		// The collection provider and the databases keep the active collection for the container's lifetime, so a switch
		// restarts the server. The answer does not touch the database and sends the browser back to the root after the restart.
		m_server.route(QString("%1/%2").arg(root, SET_CURRENT_COLLECTION), [this, root](const QHttpServerRequest& request) {
			return Authorization(
				request,
				web,
				[root](IRequester::Parameters& parameters, const QString&) {
					auto home = root;
					if (const auto session = IRequester::GetParameter(parameters, SESSION); !session.isEmpty())
						home.append("?session=").append(session);
					home = home.toHtmlEscaped();
					return QHttpServerResponse(
						"text/html",
						QString(R"(<html><head><meta http-equiv="refresh" content="3; url=%1"></head><body><a href="%1">%2</a></body></html>)").arg(home, QChar { 0x2302 }).toUtf8()
					);
				},
				[this](IRequester::Parameters& parameters) {
					const auto it     = parameters.find("id");
					const auto exists = it != parameters.end() && std::ranges::any_of(m_collectionController->GetCollections(), [&](const auto& collection) {
											return collection->id == it->second;
										});
					if (!exists || it->second == m_collectionController->GetActiveCollectionId())
						return;

					m_collectionController->SetActiveCollection(it->second);
					QTimer::singleShot(std::chrono::milliseconds(500), this, [] {
						QCoreApplication::exit(Global::RESTART_APP);
					});
				}
			);
		});

		for (const auto& [path, invoker] : descriptions)
			route(path, invoker, {});
	}

	void RouteReactApp()
	{
		m_server.route("/", [this](const QHttpServerRequest& request) {
			return Authorization(request, "/", [this](const IRequester::Parameters&, const QString& acceptEncoding) -> QHttpServerResponse {
				auto response = FromWebsite("index.html", acceptEncoding, [this](QByteArray data) {
					return data.replace("###Collection###", m_collectionController->GetActiveCollection().name.toUtf8());
				});
				return response ? QHttpServerResponse { std::move(*response) } : QHttpServerResponse { QHttpServerResponse::StatusCode::NotFound };
			});
		});

		m_server.route(QString(GET_BOOKS_API_ASSETS).arg(ARG), [this](const QString& fileName, const QHttpServerRequest& request) {
			return Authorization(request, request.url().path(), [fileName](const IRequester::Parameters&, const QString& acceptEncoding) -> QHttpServerResponse {
				if (fileName.isEmpty() || fileName.contains("..") || fileName.contains('/') || fileName.contains('\\'))
					return QHttpServerResponse { QHttpServerResponse::StatusCode::NotFound };

				auto response = FromWebsite("assets/" + fileName, acceptEncoding);
				return response ? QHttpServerResponse { std::move(*response) } : QHttpServerResponse { QHttpServerResponse::StatusCode::NotFound };
			});
		});

		using Requester = QByteArray (IReactAppRequester::*)(const std::unordered_map<QString, QString>&) const;
		static constexpr std::tuple<const char*, Requester> booksApiDescription[] {
#define OPDS_GET_BOOKS_API_ITEM(NAME) { #NAME, &IReactAppRequester::NAME },
			OPDS_GET_BOOKS_API_ITEMS_X_MACRO
#undef OPDS_GET_BOOKS_API_ITEM
		};

		for (const auto& [name, requester] : booksApiDescription)
			m_server.route(QString(GET_BOOKS_API).arg(name), [this, requester](const QHttpServerRequest& request) {
				return Authorization(request, request.url().path(), [this, requester](const IReactAppRequester::Parameters& parameters, const QString& acceptEncoding) {
					auto response = EncodeContent(std::invoke(requester, *m_reactAppRequester, std::cref(parameters)), acceptEncoding);
					ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentType, "application/json");
					return response;
				});
			});
	}

	void RouteGetBook()
	{
		m_server.route(QString(GET_BOOKS_API_COVER).arg(ARG), [this](const QString& value, const QHttpServerRequest& request) {
			return Authorization(request, request.url().path(), [this, value](const IRequester::Parameters&, const QString&) {
				QHttpServerResponse response(m_noSqlRequester->GetCover(value));
				ReplaceOrAppendHeader(response, QHttpHeaders::WellKnownHeader::ContentType, "image/jpeg");
				return response;
			});
		});

		m_server.route(QString(GET_BOOKS_API_BOOK_DATA_COMPACT).arg(ARG), [this](const QString& value, const QHttpServerRequest& request) {
			return GetBook(request, &INoSqlRequester::GetBookForDownload, value, false, true);
		});

		m_server.route(QString(GET_BOOKS_API_BOOK_DATA).arg(ARG), [this](const QString& value, const QHttpServerRequest& request) {
			return GetBook(request, &INoSqlRequester::GetBookForDownload, value, true, true);
		});

		m_server.route(QString(GET_BOOKS_API_BOOK_ZIP).arg(ARG), [this](const QString& value, const QHttpServerRequest& request) {
			return GetBook(request, &INoSqlRequester::GetBookForDownloadZip, value, true, false);
		});
	}

	QFuture<QHttpServerResponse> Authorization(const QHttpServerRequest& request, QString /*url*/, AuthorizationAllowFunctor allow, ExclusivePreparer exclusive = {}) const
	{
		auto       acceptEncoding = GetAcceptEncoding(request);
		const auto expectedAuth   = m_settings->Get(Flibrary::Constant::Settings::OPDS_AUTH, QString {});
		auto       parameters     = GetParameters<IRequester::Parameters>(request);

		if (expectedAuth.isEmpty())
			return RunRequest(std::move(allow), std::move(parameters), std::move(acceptEncoding), std::move(exclusive));

		const auto& headers       = request.headers();
		const auto  authorization = headers.value("authorization").toByteArray();
		if (authorization.isEmpty())
		{
			PLOGW << "Attempt connection without authorization from " << request.remoteAddress().toString();
			return Authenticate();
		}

		if (std::ranges::none_of(AUTH_CHECKERS, [&](const auto checker) {
				return checker(expectedAuth, authorization);
			}))
		{
			PLOGW << "Attempt connection with wrong authorization from " << request.remoteAddress().toString();
			return Authenticate();
		}

		return RunRequest(std::move(allow), std::move(parameters), std::move(acceptEncoding), std::move(exclusive));
	}

	QFuture<QHttpServerResponse> RunRequest(AuthorizationAllowFunctor allow, IRequester::Parameters parameters, QString acceptEncoding, ExclusivePreparer exclusive) const
	{
		return QtConcurrent::run([this, allow = std::move(allow), parameters = std::move(parameters), acceptEncoding = std::move(acceptEncoding), exclusive = std::move(exclusive)]() mutable {
			if (!exclusive)
			{
				const QReadLocker lock(&m_requestLock);
				return allow(parameters, acceptEncoding);
			}

			const QWriteLocker          lock(&m_requestLock);
			[[maybe_unused]] const auto ok = QMetaObject::invokeMethod(
				QCoreApplication::instance(),
				[&] {
					exclusive(parameters);
				},
				Qt::BlockingQueuedConnection
			);
			assert(ok);
			return allow(parameters, acceptEncoding);
		});
	}

private:
	mutable QReadWriteLock                                              m_requestLock;
	QLocalServer                                                        m_localServer;
	propagate_const<FilteredTcpServer*>                                 m_tcpServer { nullptr };
	QHttpServer                                                         m_server;
	std::shared_ptr<const ISettings>                                    m_settings;
	std::shared_ptr<const IRequester>                                   m_requester;
	std::shared_ptr<const IReactAppRequester>                           m_reactAppRequester;
	std::shared_ptr<const INoSqlRequester>                              m_noSqlRequester;
	PropagateConstPtr<Flibrary::ICollectionController, std::shared_ptr> m_collectionController;
};

Server::Server(
	std::shared_ptr<const ISettings>                 settings,
	std::shared_ptr<const IRequester>                requester,
	std::shared_ptr<const IReactAppRequester>        reactAppRequester,
	std::shared_ptr<const INoSqlRequester>           noSqlRequester,
	std::shared_ptr<Flibrary::ICollectionController> collectionController
)
	: m_impl(std::move(settings), std::move(requester), std::move(reactAppRequester), std::move(noSqlRequester), std::move(collectionController))
{
	PLOGV << "Server created";
}

Server::~Server()
{
	PLOGV << "Server destroyed";
}
