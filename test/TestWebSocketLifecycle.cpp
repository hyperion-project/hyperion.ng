#include <webserver/QtHttpClientWrapper.h>
#include <webserver/QtHttpServer.h>
#include <events/EventHandler.h>
#include <netutils/NetOrigin.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QPointer>
#include <QTcpSocket>
#include <QThread>
#include <QWebSocket>

#include <iostream>

namespace {
template<typename Predicate>
bool waitFor(Predicate predicate)
{
	QElapsedTimer timer;
	timer.start();
	while (!predicate() && timer.elapsed() < 5000)
	{
		QCoreApplication::processEvents();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QThread::msleep(1);
	}
	return predicate();
}
}

int main(int argc, char** argv)
{
	QCoreApplication app(argc, argv);
	NetOrigin::createInstance();

	bool passed = true;
	auto check = [&passed](const char* description, bool condition)
	{
		std::cout << (condition ? "PASS: " : "FAIL: ") << description << '\n';
		passed = passed && condition;
		return condition;
	};

	{
		QtHttpServer server;
		int disconnected = 0;
		int stopped = 0;
		QObject::connect(&server, &QtHttpServer::clientDisconnected, [&disconnected]() { ++disconnected; });
		QObject::connect(&server, &QtHttpServer::stopped, [&stopped]() { ++stopped; });
		server.start();
		if (!check("HTTP server started", server.isListening()))
			return 1;

		const QUrl url(QStringLiteral("ws://127.0.0.1:%1/").arg(server.getServerPort()));
		for (int i = 0; i < 3; ++i)
		{
			QWebSocket client;
			client.open(url);
			if (!check("WebSocket connected", waitFor([&client]() {
				return client.state() == QAbstractSocket::ConnectedState;
			})))
				return 1;

			auto* wrapper = server.findChild<QtHttpClientWrapper*>();
			QPointer<QWebSocket> accepted = wrapper ? wrapper->findChild<QWebSocket*>() : nullptr;
			if (!check("Accepted WebSocket owned by client wrapper", !accepted.isNull()))
				return 1;

			bool pongReceived = false;
			QObject::connect(&client, &QWebSocket::pong, [&pongReceived](quint64, const QByteArray&) {
				pongReceived = true;
			});
			client.ping();
			check("WebSocket exchanges frames", waitFor([&pongReceived]() { return pongReceived; }));

			client.close();
			check("Disconnected WebSocket is destroyed", waitFor([&accepted]() { return accepted.isNull(); }));
			check("Disconnect reported once", disconnected == i + 1);
		}

		QWebSocket client;
		client.open(url);
		if (!check("WebSocket connected before server stop", waitFor([&client]() {
			return client.state() == QAbstractSocket::ConnectedState;
		})))
			return 1;
		auto* wrapper = server.findChild<QtHttpClientWrapper*>();
		QPointer<QWebSocket> accepted = wrapper ? wrapper->findChild<QWebSocket*>() : nullptr;
		if (!check("Active WebSocket found before server stop", !accepted.isNull()))
			return 1;
		server.stop();
		check("Server stopped with active WebSocket", waitFor([&stopped]() { return stopped == 1; }));
		check("Active WebSocket destroyed on stop", waitFor([&accepted]() { return accepted.isNull(); }));
		check("Server stop reports one more disconnect", disconnected == 4);

		server.start();
		QTcpSocket httpClient;
		httpClient.connectToHost(QHostAddress::LocalHost, server.getServerPort());
		check("Plain TCP client connected", waitFor([&httpClient]() {
			return httpClient.state() == QAbstractSocket::ConnectedState;
		}));
		check("Plain TCP client accepted", waitFor([&server]() {
			return server.findChild<QtHttpClientWrapper*>() != nullptr;
		}));
		server.stop();
		check("Server stopped with plain TCP client", waitFor([&stopped]() { return stopped >= 2; }));
		check("Plain TCP disconnect reported", disconnected == 5);

		server.start();
		QTcpSocket invalidClient;
		invalidClient.connectToHost(QHostAddress::LocalHost, server.getServerPort());
		check("Invalid handshake client connected", waitFor([&invalidClient]() {
			return invalidClient.state() == QAbstractSocket::ConnectedState;
		}));
		invalidClient.write("GET / HTTP/1.1\r\nHost: localhost\r\nUpgrade: websocket\r\n"
		                    "Connection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
		                    "Sec-WebSocket-Version: 999\r\n\r\n");
		check("Invalid WebSocket handshake disconnected", waitFor([&disconnected]() {
			return disconnected == 6;
		}));
		check("Invalid handshake wrapper destroyed", waitFor([&server]() {
			return server.findChild<QtHttpClientWrapper*>() == nullptr;
		}));
		server.stop();
	}

	{
		QThread thread;
		auto* context = new QObject();
		context->moveToThread(&thread);
		QObject::connect(&thread, &QThread::finished, context, &QObject::deleteLater);
		thread.start();
		quint16 port = 0;
		QPointer<QtHttpServer> server;
		QMetaObject::invokeMethod(context, [&]() {
			server = new QtHttpServer();
			QObject::connect(server.data(), &QtHttpServer::stopped, &thread, &QThread::quit, Qt::DirectConnection);
			QObject::connect(&thread, &QThread::finished, server.data(), &QObject::deleteLater);
			server->start();
			port = server->getServerPort();
		}, Qt::BlockingQueuedConnection);

		QWebSocket client;
		client.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/").arg(port)));
		const bool connected = waitFor([&client]() {
			return client.state() == QAbstractSocket::ConnectedState;
		});
		check("WebSocket connected to threaded server", connected);

		QPointer<QWebSocket> accepted;
		QMetaObject::invokeMethod(server.data(), [&]() {
			auto* wrapper = server->findChild<QtHttpClientWrapper*>();
			accepted = wrapper ? wrapper->findChild<QWebSocket*>() : nullptr;
		}, Qt::BlockingQueuedConnection);
		check("Threaded server owns accepted WebSocket", !accepted.isNull());

		QMetaObject::invokeMethod(server.data(), "stop", Qt::QueuedConnection);
		const bool finished = waitFor([&thread]() { return !thread.isRunning(); });
		check("Threaded server stopped", finished);
		if (!finished)
		{
			thread.quit();
			thread.wait();
		}
		check("Threaded server deleted", server.isNull());
		check("Threaded WebSocket deleted before thread exit", accepted.isNull());
	}

	EventHandler::destroyInstance();
	NetOrigin::destroyInstance();
	return passed ? 0 : 1;
}
