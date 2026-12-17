#include "OpdsController.h"

#include <QCoreApplication>
#include <QDir>
#include <QLocalSocket>
#include <QProcess>
#include <QTimer>

#include "fnd/observable.h"

#include "interface/constants/ProductConstant.h"

#include "log.h"

using namespace HomeCompa;
using namespace Flibrary;

namespace {

constexpr auto STARTUP_KEY = "FLibrary OPDS server";

QString GetOpdsPath()
{
	return QCoreApplication::applicationDirPath() + "/opds";
}

} // namespace

struct OpdsController::Impl final : Observable<IObserver>
{
	std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider;

	QLocalSocket socket;
	QTimer       timer;

	explicit Impl(std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider)
		: platformUtilProvider { std::move(platformUtilProvider) }
	{
		QObject::connect(&socket, &QLocalSocket::connected, [&] {
			PLOGD << "OPDS connected";
			Perform(&IObserver::OnRunningChanged);
			timer.stop();
		});

		QObject::connect(&socket, &QLocalSocket::disconnected, [&] {
			PLOGD << "OPDS disconnected";
			Perform(&IObserver::OnRunningChanged);
		});

		QObject::connect(&socket, &QLocalSocket::errorOccurred, [&] {
			PLOGD << "OPDS error occurred: " << socket.errorString();
			Perform(&IObserver::OnRunningChanged);
		});

		timer.setInterval(std::chrono::seconds(1));
		timer.setSingleShot(false);
		QObject::connect(&timer, &QTimer::timeout, [this] {
			socket.connectToServer(Constant::OPDS_SERVER_NAME);
		});
	}
};

OpdsController::OpdsController(std::shared_ptr<const Platform::IPlatformUtilProvider> platformUtilProvider)
	: m_impl(std::move(platformUtilProvider))
{
	PLOGV << "OpdsController created";
	m_impl->socket.connectToServer(Constant::OPDS_SERVER_NAME);
}

OpdsController::~OpdsController()
{
	PLOGV << "OpdsController destroyed";
}

bool OpdsController::IsRunning() const
{
	return m_impl->socket.state() == QLocalSocket::ConnectedState;
}

void OpdsController::Start(const QString& cmdLine)
{
	assert(!IsRunning());

	if (QProcess::startDetached(GetOpdsPath(), cmdLine.split(' ', Qt::SkipEmptyParts)))
		m_impl->timer.start();
}

void OpdsController::Stop()
{
	assert(IsRunning());
	auto& socket = m_impl->socket;
	socket.write(Constant::OPDS_SERVER_COMMAND_STOP);
	socket.flush();
	socket.waitForBytesWritten();
	PLOGD << "OPDS " << Constant::OPDS_SERVER_COMMAND_STOP << " sent";
}

void OpdsController::Restart()
{
	if (!IsRunning())
		return;

	auto& socket = m_impl->socket;
	socket.write(Constant::OPDS_SERVER_COMMAND_RESTART);
	socket.flush();
	socket.waitForBytesWritten();
	PLOGD << "OPDS " << Constant::OPDS_SERVER_COMMAND_RESTART << " sent";
}

void OpdsController::RegisterObserver(IObserver* observer)
{
	m_impl->Register(observer);
}

void OpdsController::UnregisterObserver(IObserver* observer)
{
	m_impl->Unregister(observer);
}

bool OpdsController::InStartup() const
{
	return m_impl->platformUtilProvider->IsAppAddedToAutostart(STARTUP_KEY);
}

void OpdsController::AddToStartup(const QString& cmdLine) const
{
	m_impl->platformUtilProvider->AddToAutostart(STARTUP_KEY, GetOpdsPath(), cmdLine);
}

void OpdsController::RemoveFromStartup() const
{
	m_impl->platformUtilProvider->RemoveFromAutostart(STARTUP_KEY);
}
