#include <flatbufserver/FlatBufferServer.h>
#include <protoserver/ProtoServer.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QThread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>

// A client sends messages, does not read the replies and resets its connection.
// The servers run in this thread: they see the messages and the reset only in processEvents().
// Build with AddressSanitizer to detect any use of the client object after its deletion.

namespace {
void processEvents(int milliseconds)
{
	QElapsedTimer timer;
	timer.start();
	while (timer.elapsed() < milliseconds)
	{
		QCoreApplication::processEvents();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QThread::msleep(1);
	}
}

int connectTo(quint16 port)
{
	int const fd = ::socket(AF_INET, SOCK_STREAM, 0);
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_port = htons(port);
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (fd >= 0 && ::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0)
	{
		::close(fd);
		return -1;
	}
	return fd;
}

bool sendAll(int fd, const QByteArray& data)
{
	return ::send(fd, data.constData(), static_cast<size_t>(data.size()), 0) == static_cast<ssize_t>(data.size());
}

bool sendAndReset(quint16 port, const QByteArray& data)
{
	int const fd = connectTo(port);
	if (fd < 0)
		return false;
	bool const sent = sendAll(fd, data);
	linger const reset{1, 0};
	bool const set = ::setsockopt(fd, SOL_SOCKET, SO_LINGER, &reset, sizeof(reset)) == 0;
	::close(fd);
	return sent && set;
}

bool getsReply(quint16 port, const QByteArray& data)
{
	int const fd = connectTo(port);
	if (fd < 0)
		return false;
	bool const sent = sendAll(fd, data);
	processEvents(100);
	char reply[256];
	ssize_t const size = ::recv(fd, reply, sizeof(reply), MSG_DONTWAIT);
	::close(fd);
	processEvents(50);
	return sent && size > 4;
}

quint16 freePort()
{
	QTcpServer server;
	server.listen(QHostAddress::LocalHost);
	return server.serverPort();
}

template<typename Server>
bool test(const char* name, const QByteArray& message, int messages)
{
	quint16 const port = freePort();
	Server server(QJsonDocument(QJsonObject{{"port", port}, {"enable", true}}));
	server.initServer();
	server.open();

	bool passed = getsReply(port, message);
	std::cout << (passed ? "PASS: " : "FAIL: ") << name << " replies to a client" << std::endl;

	bool resets = true;
	for (int i = 0; i < 20; ++i)
	{
		resets = sendAndReset(port, message.repeated(messages)) && resets;
		processEvents(20);
	}
	std::cout << (resets ? "PASS: " : "FAIL: ") << name << " survives clients that reset the connection" << std::endl;

	bool const alive = getsReply(port, message);
	std::cout << (alive ? "PASS: " : "FAIL: ") << name << " still replies" << std::endl;

	// close the server while a client is connected
	int const fd = connectTo(port);
	processEvents(50);
	server.stop();
	processEvents(50);
	::close(fd);
	return passed && resets && alive && fd >= 0;
}
}

int main(int argc, char** argv)
{
	//Initialize tracing pattern for QT logging
	setTracingLogPattern();

	QSharedPointer<Logger> log = Logger::getInstance("TestResult");
	Logger::setLogLevel(Logger::LogLevel::Info);

	QCoreApplication app(argc, argv);

	// an unknown field only, the required command is missing
	bool const proto = test<ProtoServer>("Protobuf server", QByteArray::fromHex("00000003a00601"), 1);
	// messages of length zero, each is answered with an error
	bool const flat = test<FlatBufferServer>("FlatBuffer server", QByteArray(4, '\0'), 1000);
	return proto && flat ? 0 : 1;
}
