#ifndef PROVIDERRESTAPI_H
#define PROVIDERRESTAPI_H

// Local-Hyperion includes
#include <utils/Logger.h>

// Qt includes
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QSslCertificate>
#include <QUrlQuery>

#include <QFile>
#include <QBasicTimer>
#include <QPointer>
#include <QTimerEvent>
#include <QLoggingCategory>

#include <chrono>
#include <functional>

Q_DECLARE_LOGGING_CATEGORY(restapi_msg_request);
Q_DECLARE_LOGGING_CATEGORY(restapi_msg_reply_success);
Q_DECLARE_LOGGING_CATEGORY(restapi_msg_reply_error);

constexpr std::chrono::milliseconds DEFAULT_REST_TIMEOUT{ 2000 };

//Set QNetworkReply timeout without external timer
//https://stackoverflow.com/questions/37444539/how-to-set-qnetworkreply-timeout-without-external-timer

class ReplyTimeout : public QObject
{
	Q_OBJECT

public:
	enum class HandleMethod { Abort, Close };

	ReplyTimeout(QNetworkReply* reply, const int timeout, HandleMethod method = HandleMethod::Abort) :
		QObject(reply), m_method(method)
	{
		Q_ASSERT(reply);
		if (reply && reply->isRunning()) {
			m_timer.start(timeout, this);
			connect(reply, &QNetworkReply::finished, this, &QObject::deleteLater);
		}
	}

	bool isTimedout() const
	{
		return m_timedout;
	}

	static std::unique_ptr<ReplyTimeout> set(QNetworkReply* reply, const int timeout, HandleMethod method = HandleMethod::Abort)
	{
		return std::make_unique<ReplyTimeout>(reply, timeout, method);
	}

signals:
	void timedout();

private:

	void timerEvent(QTimerEvent * ev) override {
		if (!m_timer.isActive() || ev->timerId() != m_timer.timerId())
			return;
		auto reply = static_cast<QNetworkReply*>(parent());
		if (reply->isRunning())
		{
			m_timedout = true;
			emit timedout();
			if (m_method == HandleMethod::Close)
				reply->close();
			else if (m_method == HandleMethod::Abort)
				reply->abort();
			m_timer.stop();
		}
	}

	QBasicTimer m_timer;
	HandleMethod m_method;
	bool m_timedout{false};
};

enum class HttpStatusCode {
	Undefined	 = 0,
	NoContent    = 204,
	BadRequest   = 400,
	UnAuthorized = 401,
	Forbidden    = 403,
	NotFound     = 404,
	TooManyRequests = 429
};

///
/// Response object for REST-API calls and JSON-responses
///
class httpResponse
{
public:
	httpResponse() = default;

	bool error() const { return _hasError; }
	void setError(const bool hasError) { _hasError = hasError; }

	QJsonDocument getBody() const { return _responseBody; }
	void setBody(const QJsonDocument& body) { _responseBody = body; }


	QByteArray getHeader(const QByteArray& header) const;
	void setHeaders(const QList<QNetworkReply::RawHeaderPair>& pairs);

	QString getErrorReason() const { return _errorReason; }
	void setErrorReason(const QString& errorReason) { _errorReason = errorReason; }

	HttpStatusCode getHttpStatusCode() const { return _httpStatusCode; }
	void setHttpStatusCode(HttpStatusCode httpStatusCode) { _httpStatusCode = httpStatusCode; }

	QNetworkReply::NetworkError getNetworkReplyError() const { return _networkReplyError; }
	void setNetworkReplyError(const QNetworkReply::NetworkError networkReplyError) { _networkReplyError = networkReplyError; }

private:

	QJsonDocument _responseBody {};
	QHash<QByteArray, QByteArray> _responseHeaders;

	bool _hasError = false;
	QString _errorReason;

	HttpStatusCode _httpStatusCode = HttpStatusCode::NoContent;
	QNetworkReply::NetworkError _networkReplyError { QNetworkReply::NoError };
};

///
/// Wrapper class supporting REST-API calls with JSON requests and responses
///
/// Usage sample:
/// @code
///
/// QScopedPointer<ProviderRestApi> _restApi;
///
/// _restApi.reset(new ProviderRestApi(hostName, port));
///
/// _restApi->setBasePath( QString("/api/%1/").arg(token) );
/// _restApi->setPath( QString("%1/%2").arg( "groups" ).arg( groupId ) );
///
/// httpResponse response = _restApi->get();
/// if ( !response.error() )
///		response.getBody();
///
///
///@endcode
///

class ProviderRestApi : public QObject
{
	Q_OBJECT

public:

	///
	/// @brief Constructor of the REST-API wrapper
	///
	ProviderRestApi();

	///
	/// @brief Constructor of the REST-API wrapper
	///
	/// @param[in] host
	/// @param[in] port
	///
	explicit ProviderRestApi(const QString& host, int port);

	///
	/// @brief Constructor of the REST-API wrapper
	///
	/// @param[in] scheme
	/// @param[in] host
	/// @param[in] port
	///
	explicit ProviderRestApi(const QString& scheme, const QString& host, int port);

	///
	/// @brief Constructor of the REST-API wrapper
	///
	/// @param[in] host
	/// @param[in] port
	/// @param[in] API base-path
	///
	explicit ProviderRestApi(const QString& host, int port, const QString& basePath);

	///
	/// @brief Constructor of the REST-API wrapper
	///
	/// @param[in] scheme
	/// @param[in] host
	/// @param[in] port
	/// @param[in] API base-path
	///
	explicit ProviderRestApi(const QString& scheme, const QString& host, int port, const QString& basePath);

	///
	/// @brief Destructor of the REST-API wrapper
	///
	~ProviderRestApi() override;

	///
	/// @brief Set the API's scheme
	///
	/// @param[in] scheme
	///
	void setScheme(const QString& scheme);

	///
	/// @brief Get the API's scheme
	///
	/// return schme
	///
	QString getScheme() const { return _apiUrl.scheme(); }

	///
	/// @brief Set an API's host
	///
	/// @param[in] host
	///
	void setHost(const QString& host) { _apiUrl.setHost(host); }

	///
	/// @brief Set an API's port
	///
	/// @param[in] port
	///
	void setPort(const int port) { _apiUrl.setPort(port); }

	///
	/// @brief Get the API's port
	///
	/// return port
	///
	int getPort() const { return _apiUrl.port(); }

	///
	/// @brief Set an API's url
	///
	/// @param[in] url, e.g. "http://locahost:60351/chromalink/"
	///
	void setUrl(const QUrl& url);

	///
	/// @brief Get the URL as defined using scheme, host, port, API-basepath, path, query, fragment
	///
	/// @return url
	///
	QUrl getUrl() const;

	///
	/// @brief Set an API's base path (the stable path element before addressing resources)
	///
	/// @param[in] pathElements to form a path, e.g. (clip,v2,resource) results in "/clip/v2/resource"
	///
	void setBasePath(const QStringList& pathElements);

	///
	/// @brief Set an API's base path (the stable path element before addressing resources)
	///
	/// @param[in] basePath, e.g. "/api/v1/" or "/json"
	///
	void setBasePath(const QString& basePath);

	///
	/// @brief Clear an API's base path (the stable path element before addressing resources)
	///
	void clearBasePath();

	///
	/// @brief Set an API's path to address resources
	///
	/// @param[in] path, e.g. "/lights/1/state/"
	///
	void setPath(const QString& path);

	///
	/// @brief Set an API's path to address resources
	///
	/// @param[in] pathElements to form a path, e.g. (lights,1,state) results in "/lights/1/state/"
	///
	void setPath(const QStringList& pathElements);

	///
	/// @brief Clear an API's path
	///
	void clearPath();

	///
	/// @brief Append an API's path element to path set before
	///
	/// @param[in] path
	///
	void appendPath(const QString& appendPath);

	///
	/// @brief Append API's path elements to path set before
	///
	/// @param[in] pathElements
	///
	void appendPath(const QStringList& pathElements);

	///
	/// @brief Set an API's fragment
	///
	/// @param[in] fragment, e.g. "question3"
	///
	void setFragment(const QString& fragment);

	///
	/// @brief Set an API's query string
	///
	/// @param[in] query, e.g. "&A=128&FX=0"
	///
	void setQuery(const QUrlQuery& query);


	QString getBasePath() const {return _basePath;}
	QString getPath() const {return _path;}

	///
	/// @brief Execute GET request
	///
	/// @return Response The body of the response in JSON
	///
	httpResponse get();

	///
	/// @brief Execute GET request
	///
	/// @param[in] url GET request for URL
	/// @return Response The body of the response in JSON
	///
	httpResponse get(const QUrl& url);

	/// @brief Execute PUT request
	///
	/// @param[in] body The body of the request in JSON
	/// @return Response The body of the response in JSON
	///
	httpResponse put(const QJsonObject& body);

	///
	/// @brief Execute PUT request
	///
	/// @param[in] body The body of the request in JSON
	/// @return Response The body of the response in JSON
	///
	httpResponse put(const QString& body = "");

	///
	/// @brief Execute PUT request
	///
	/// @param[in] URL for PUT request
	/// @param[in] body The body of the request in JSON
	/// @return Response The body of the response in JSON
	///
	httpResponse put(const QUrl &url, const QByteArray& body);

	///
	/// @brief Execute POST request
	///
	/// @param[in] body The body of the request in JSON
	/// @return Response The body of the response in JSON
	///
	httpResponse post(const QString& body = "");

	/// @brief Execute POST request
	///
	/// @param[in] body The body of the request in JSON
	/// @return Response The body of the response in JSON
	///
	httpResponse post(const QJsonObject& body);

	///
	/// @brief Execute POST request
	///
	/// @param[in] URL for POST request
	/// @param[in] body The body of the request in JSON
	/// @return Response The body of the response in JSON
	///
	httpResponse post(const QUrl &url, const QByteArray& body);

	///
	/// @brief Execute DELETE request
	///
	/// @param[in] URL (Resource) for DELETE request
	/// @return Response The body of the response in JSON
	///
	httpResponse deleteResource(const QUrl& url);

	using ResponseCallback = std::function<void(const httpResponse&)>;

	/// @brief Execute GET request asynchronously without blocking.
	void getAsync(const QPointer<QObject>& context, ResponseCallback callback);
	void getAsync(const QUrl& url, const QPointer<QObject>& context, ResponseCallback callback);

	/// @brief Execute PUT request asynchronously without blocking.
	void putAsync(const QJsonObject& body, const QPointer<QObject>& context, ResponseCallback callback);
	void putAsync(const QString& body, const QPointer<QObject>& context, ResponseCallback callback);
	void putAsync(const QUrl& url, const QByteArray& body, const QPointer<QObject>& context, ResponseCallback callback);

	/// @brief Execute POST request asynchronously without blocking.
	void postAsync(const QJsonObject& body, const QPointer<QObject>& context, ResponseCallback callback);
	void postAsync(const QString& body, const QPointer<QObject>& context, ResponseCallback callback);
	void postAsync(const QUrl& url, const QByteArray& body, const QPointer<QObject>& context, ResponseCallback callback);

	/// @brief Execute DELETE request asynchronously without blocking.
	void deleteResourceAsync(const QUrl& url, const QPointer<QObject>& context, ResponseCallback callback);

	///
	/// @brief Handle responses for REST requests
	///
	/// @param[in] reply Network reply
	/// @return Response The body of the response in JSON
	///
	httpResponse getResponse(QNetworkReply* const& reply) const;

	///
	/// Adds a header field.
	///
	/// @param[in] The type of the header field.
	/// @param[in] The value of the header field.
	/// If the header field exists, the value will be combined as comma separated string.
	void setHeader(QNetworkRequest::KnownHeaders header, const QVariant& value);

	///
	/// Set a header field.
	///
	/// @param[in] The type of the header field.
	/// @param[in] The value of the header field.
	/// If the header field exists, the value will override the previous setting.
	void setHeader(const QByteArray &headerName, const QByteArray &headerValue);

	///
	/// Remove all header fields.
	///
	void removeAllHeaders() { _networkRequestHeaders = QNetworkRequest(); }

	///
	/// Sets the timeout time frame after a request is aborted
	/// Zero means no timer is set.
	///
	/// @param[in] timeout in milliseconds.
	void setTransferTimeout(std::chrono::milliseconds timeout = DEFAULT_REST_TIMEOUT) { _requestTimeout = timeout; }
	void setTransferTimeout(int timeout = DEFAULT_REST_TIMEOUT.count()) { _requestTimeout = std::chrono::milliseconds(timeout); }


	bool setCaCertificate(const QString& caFileName);

	void acceptSelfSignedCertificates(bool accept);

	void setAlternateServerIdentity(const QString& serverIdentity);
	QString getAlternateServerIdentity() const;

	///
	/// @brief Set the common logger for LED-devices.
	///
	/// @param[in] log The logger to be used
	///
	void setLogger(QSharedPointer<Logger> log) { _log = log; }

protected slots:
	/// Handle the SSLErrors
	void onSslErrors(QNetworkReply* reply, const QList<QSslError>& errors);

private:

	///
	/// @brief Append an API's path element to path given as param
	///
	/// @param[in/out] path to be updated
	/// @param[in] path, element to be appended
	///
	static void appendPath (QString &path, const QString &appendPath) ;


	httpResponse executeOperation(QNetworkAccessManager::Operation op, const QUrl& url, const QByteArray& body = {});
	void executeOperationAsync(QNetworkAccessManager::Operation op, const QUrl& url, const QByteArray& body, const QPointer<QObject>& context, ResponseCallback callback);
	QNetworkReply* startOperation(QNetworkAccessManager::Operation op, const QUrl& url, const QByteArray& body, QString& opCode);
	httpResponse finishOperation(QNetworkAccessManager::Operation op, const QUrl& url, const QByteArray& body, const QString& opCode, const QDateTime& start, QNetworkReply* reply) const;

	bool handleSslError(const QSslError& error, const QSslConfiguration& sslConfig);

	bool checkServerIdentity(const QSslConfiguration& sslConfig) const;

	bool matchesPinnedCertificate(const QSslCertificate& certificate);

	QSharedPointer<Logger> _log;

	/// QNetworkAccessManager object for sending REST-requests.
	QScopedPointer<QNetworkAccessManager> _networkManager;

	std::chrono::milliseconds _requestTimeout;

	QUrl _apiUrl;

	QString _basePath;
	QString _path;

	QString _fragment;
	QUrlQuery _query;

	QNetworkRequest _networkRequestHeaders;
	QList<QSslCertificate> _caCertificates;
	QSslConfiguration _requestSslConfiguration;

	QString _serverIdentity;
	bool _isSelfSignedCertificateAccepted;
};

#endif // PROVIDERRESTAPI_H
