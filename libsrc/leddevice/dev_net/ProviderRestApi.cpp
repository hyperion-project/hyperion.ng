// Local-Hyperion includes
#include "ProviderRestApi.h"

#include <chrono>

#include <QObject>
#include <QEventLoop>
#include <QNetworkReply>
#include <QByteArray>
#include <QJsonObject>

#include <QList>
#include <QHash>
#include <QFile>
#include <QDir>
#include <QStandardPaths>

#include <QSslSocket>

Q_LOGGING_CATEGORY(restapi_msg_request, "hyperion.restapi.msg.request");
Q_LOGGING_CATEGORY(restapi_msg_reply_success, "hyperion.restapi.msg.reply.success");
Q_LOGGING_CATEGORY(restapi_msg_reply_error, "hyperion.restapi.msg.reply.error");

// Constants
namespace {

const QChar ONE_SLASH = '/';

} //End of constants

ProviderRestApi::ProviderRestApi(const QString& scheme, const QString& host, int port, const QString& basePath)
	: _log(Logger::getInstance("LEDDEVICE"))
	, _networkManager(new QNetworkAccessManager())
	, _requestTimeout(DEFAULT_REST_TIMEOUT)
	, _isSelfSignedCertificateAccepted(false)
{
	TRACK_SCOPE();

	_apiUrl.setScheme(scheme);
	_apiUrl.setHost(host);
	_apiUrl.setPort(port);
	_basePath = basePath;

#if (QT_VERSION >= QT_VERSION_CHECK(5, 9, 0))
	_networkManager->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
#endif
}

ProviderRestApi::ProviderRestApi(const QString& scheme, const QString& host, int port)
	: ProviderRestApi(scheme, host, port, "") {}

ProviderRestApi::ProviderRestApi(const QString& host, int port, const QString& basePath)
	: ProviderRestApi((port == 443) ? "https" : "http", host, port, basePath) {}

ProviderRestApi::ProviderRestApi(const QString& host, int port)
	: ProviderRestApi(host, port, "") {}

ProviderRestApi::ProviderRestApi()
	: ProviderRestApi("", -1) {}

ProviderRestApi::~ProviderRestApi()
{
	TRACK_SCOPE();
}

void ProviderRestApi::setScheme(const QString& scheme)
{
	_apiUrl.setScheme(scheme);
}

void ProviderRestApi::setUrl(const QUrl& url)
{
	_apiUrl = url;
	_basePath = url.path();
}

void ProviderRestApi::setBasePath(const QStringList& pathElements)
{
	setBasePath(pathElements.join(ONE_SLASH));
}

void ProviderRestApi::setBasePath(const QString& basePath)
{
	_basePath.clear();
	appendPath(_basePath, basePath);
}

void ProviderRestApi::clearBasePath()
{
	_basePath.clear();
}

void ProviderRestApi::setPath(const QStringList& pathElements)
{
	_path.clear();
	appendPath(_path, pathElements.join(ONE_SLASH));
}

void ProviderRestApi::setPath(const QString& path)
{
	_path.clear();
	appendPath(_path, path);
}

void ProviderRestApi::clearPath()
{
	_path.clear();
}

void ProviderRestApi::appendPath(const QString& path)
{
	appendPath(_path, path);
}

void ProviderRestApi::appendPath(const QStringList& pathElements)
{
	appendPath(_path, pathElements.join(ONE_SLASH));
}

void ProviderRestApi::appendPath ( QString& path, const QString &appendPath)
{
	if (!appendPath.isEmpty() && appendPath != ONE_SLASH)
	{
		if (path.isEmpty() || path == ONE_SLASH)
		{
			path.clear();
			if (appendPath[0] != ONE_SLASH)
			{
				path.push_back(ONE_SLASH);
			}
		}
		else if (path[path.size() - 1] == ONE_SLASH && appendPath[0] == ONE_SLASH)
		{
			path.chop(1);
		}
		else if (path[path.size() - 1] != ONE_SLASH && appendPath[0] != ONE_SLASH)
		{
			path.push_back(ONE_SLASH);
		}
		else
		{
			// Only one slash.
		}

		path.append(appendPath);
	}
}

void ProviderRestApi::setFragment(const QString& fragment)
{
	_fragment = fragment;
}

void ProviderRestApi::setQuery(const QUrlQuery& query)
{
	_query = query;
}

QUrl ProviderRestApi::getUrl() const
{
	QUrl url = _apiUrl;

	QString fullPath = _basePath;
	appendPath(fullPath, _path);

	url.setPath(fullPath);
	url.setFragment(_fragment);
	url.setQuery(_query);
	return url;
}

httpResponse ProviderRestApi::get()
{
	return get(getUrl());
}

httpResponse ProviderRestApi::get(const QUrl& url)
{
	return executeOperation(QNetworkAccessManager::GetOperation, url);
}

httpResponse ProviderRestApi::put(const QJsonObject &body)
{
	return put( getUrl(), QJsonDocument(body).toJson(QJsonDocument::Compact));
}

httpResponse ProviderRestApi::put(const QString &body)
{
	return put( getUrl(), body.toUtf8() );
}

httpResponse ProviderRestApi::put(const QUrl &url, const QByteArray &body)
{
	return executeOperation(QNetworkAccessManager::PutOperation, url, body);
}

httpResponse ProviderRestApi::post(const QJsonObject& body)
{
	return post( getUrl(), QJsonDocument(body).toJson(QJsonDocument::Compact));
}

httpResponse ProviderRestApi::post(const QString& body)
{
	return post( getUrl(), body.toUtf8() );
}

httpResponse ProviderRestApi::post(const QUrl& url, const QByteArray& body)
{
	return executeOperation(QNetworkAccessManager::PostOperation, url, body);
}

httpResponse ProviderRestApi::deleteResource(const QUrl& url)
{
	return executeOperation(QNetworkAccessManager::DeleteOperation, url);
}

void ProviderRestApi::getAsync(const QPointer<QObject>& context, ResponseCallback callback)
{
	getAsync(getUrl(), context, std::move(callback));
}

void ProviderRestApi::getAsync(const QUrl& url, const QPointer<QObject>& context, ResponseCallback callback)
{
	executeOperationAsync(QNetworkAccessManager::GetOperation, url, {}, context, std::move(callback));
}

void ProviderRestApi::putAsync(const QJsonObject& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	putAsync(getUrl(), QJsonDocument(body).toJson(QJsonDocument::Compact), context, std::move(callback));
}

void ProviderRestApi::putAsync(const QString& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	putAsync(getUrl(), body.toUtf8(), context, std::move(callback));
}

void ProviderRestApi::putAsync(const QUrl& url, const QByteArray& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	executeOperationAsync(QNetworkAccessManager::PutOperation, url, body, context, std::move(callback));
}

void ProviderRestApi::postAsync(const QJsonObject& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	postAsync(getUrl(), QJsonDocument(body).toJson(QJsonDocument::Compact), context, std::move(callback));
}

void ProviderRestApi::postAsync(const QString& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	postAsync(getUrl(), body.toUtf8(), context, std::move(callback));
}

void ProviderRestApi::postAsync(const QUrl& url, const QByteArray& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	executeOperationAsync(QNetworkAccessManager::PostOperation, url, body, context, std::move(callback));
}

void ProviderRestApi::deleteResourceAsync(const QUrl& url, const QPointer<QObject>& context, ResponseCallback callback)
{
	executeOperationAsync(QNetworkAccessManager::DeleteOperation, url, {}, context, std::move(callback));
}

QNetworkReply* ProviderRestApi::startOperation(QNetworkAccessManager::Operation operation, const QUrl& url, const QByteArray& body, QString& opCode)
{
	QNetworkRequest request(_networkRequestHeaders);
	request.setUrl(url);
	request.setOriginatingObject(this);

#ifndef QT_NO_SSL
	if (!_caCertificates.isEmpty() && url.scheme().compare("https", Qt::CaseInsensitive) == 0)
	{
		request.setSslConfiguration(_requestSslConfiguration);
	}
#endif

#if (QT_VERSION >= QT_VERSION_CHECK(5, 15, 0))
	_networkManager->setTransferTimeout(static_cast<int>(_requestTimeout.count()));
#endif

	switch (operation) {
	case QNetworkAccessManager::GetOperation:
		opCode = "GET";
		return _networkManager->get(request);
	case QNetworkAccessManager::PutOperation:
		opCode = "PUT";
		return _networkManager->put(request, body);
	case QNetworkAccessManager::PostOperation:
		opCode = "POST";
		return _networkManager->post(request, body);
	case QNetworkAccessManager::DeleteOperation:
		opCode = "DELETE";
		return _networkManager->deleteResource(request);
	default:
		Error(_log, "Unsupported operation");
		return nullptr;
	}
}

httpResponse ProviderRestApi::finishOperation(QNetworkAccessManager::Operation operation, const QUrl& url, const QByteArray& body, const QString& opCode, const QDateTime& start, QNetworkReply* reply) const
{
	QDateTime const end = QDateTime::currentDateTime();

	TRACK_SCOPE_SUBCOMPONENT_CATEGORY(restapi_msg_request) << "[" << url.toString() << "]," << opCode << "[" << body << "]";
	httpResponse response = (reply->operation() == operation) ? getResponse(reply) : httpResponse();

	Debug(_log, "%s took %lldms, HTTP %d: [%s] [%s]", QSTRING_CSTR(opCode), start.msecsTo(end), response.getHttpStatusCode(), QSTRING_CSTR(url.toString()), body.constData());
	if (response.error())
	{
		TRACK_SCOPE_SUBCOMPONENT_CATEGORY(restapi_msg_reply_error) << opCode << "took" << start.msecsTo(end) << "ms, Error: " << response.getErrorReason() << ", Response:" << response.getBody().toJson(QJsonDocument::Compact);
		Debug(_log, "Error reason: %s, Response: %s", QSTRING_CSTR(response.getErrorReason()), response.getBody().toJson(QJsonDocument::Compact).constData());
	}
	else
	{
		TRACK_SCOPE_SUBCOMPONENT_CATEGORY(restapi_msg_reply_success) << opCode << "took" << start.msecsTo(end) << "ms, Result [" << static_cast<int>(response.getHttpStatusCode()) << "], Response:" << response.getBody().toJson(QJsonDocument::Compact);
	}

	reply->deleteLater();
	return response;
}

void ProviderRestApi::executeOperationAsync(QNetworkAccessManager::Operation operation, const QUrl& url, const QByteArray& body, const QPointer<QObject>& context, ResponseCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	QDateTime const start = QDateTime::currentDateTime();
	QString opCode;
	QNetworkReply* reply = startOperation(operation, url, body, opCode);
	if (reply == nullptr)
	{
		callback(httpResponse());
		return;
	}

#if (QT_VERSION < QT_VERSION_CHECK(5, 15, 0))
	ReplyTimeout::set(reply, _requestTimeout.count()).release();
#endif

	QPointer<ProviderRestApi> self(this);
	QObject::connect(reply, &QNetworkReply::finished, context.data(),
		[self, reply, operation, url, body, opCode, start, context, callback = std::move(callback)]() mutable {
			auto cb = std::move(callback);
			callback = nullptr;
			if (self.isNull() || context.isNull())
			{
				reply->deleteLater();
				return;
			}
			httpResponse const response = self->finishOperation(operation, url, body, opCode, start, reply);
			// Queue callback delivery so reply->deleteLater() executes before cb drops the last
			// QSharedPointer<LedDevice> (which owns ProviderRestApi and QNetworkAccessManager).
			QMetaObject::invokeMethod(context.data(), [cb = std::move(cb), response]() {
				cb(response);
			}, Qt::QueuedConnection);
		});
}

httpResponse ProviderRestApi::executeOperation(QNetworkAccessManager::Operation operation, const QUrl& url, const QByteArray& body)
{
	QDateTime const start = QDateTime::currentDateTime();
	QString opCode;
	QNetworkReply* reply = startOperation(operation, url, body, opCode);
	if (reply == nullptr)
	{
		return httpResponse();
	}

	// Connect requestFinished signal to quit slot of the loop.
	QEventLoop loop;
	QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

#if (QT_VERSION < QT_VERSION_CHECK(5, 15, 0))
	ReplyTimeout* timeout = ReplyTimeout::set(reply, _requestTimeout.count());
#endif

	// Go into the loop until the request is finished.
	loop.exec();

	return finishOperation(operation, url, body, opCode, start, reply);
}
namespace {
QString getReplyErrorReason(QNetworkReply* const& reply, const httpResponse& response)
{
	auto const httpStatusCode = response.getHttpStatusCode();

	//Handle non HTTP network errors
	if (reply->error() != QNetworkReply::NoError && httpStatusCode == HttpStatusCode::Undefined)
	{
		if (reply->error() == QNetworkReply::OperationCanceledError || reply->error() == QNetworkReply::TimeoutError)
		{
			return "Network request timeout error";
		}

		return reply->errorString();
	}

	if (httpStatusCode != HttpStatusCode::NoContent) {
		QString const httpReason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
		QString advise;
		switch ( httpStatusCode ) {
		case HttpStatusCode::BadRequest:
			advise = "Check Request Body";
			break;
		case HttpStatusCode::UnAuthorized:
			advise = "Check Authorization Token (API Key)";
			break;
		case HttpStatusCode::Forbidden:
			advise = "No permission to access the given resource";
			break;
		case HttpStatusCode::NotFound:
			advise = "Check Resource given";
			break;
		case HttpStatusCode::TooManyRequests:
		{
			QString const retryAfterTime = response.getHeader("Retry-After");
			if (!retryAfterTime.isEmpty())
			{
				advise = "Retry-After: " + response.getHeader("Retry-After");
			}
		}
		break;
		default:
			advise = httpReason;
			break;
		}
		return QString ("[%1 %2] - %3").arg(static_cast<int>(httpStatusCode)).arg(httpReason, advise);
	}
	return reply->errorString();
}
}

httpResponse ProviderRestApi::getResponse(QNetworkReply* const& reply) const
{
	httpResponse response;

	if (reply == nullptr)
	{
		response.setError(true);
		response.setErrorReason("Reply is null");
		return response;
	}

	auto httpStatusCode {HttpStatusCode::Undefined};
	auto const statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
	if ( statusCode.isValid() )
	{
		httpStatusCode = static_cast<HttpStatusCode>(statusCode.toInt());
	}

	response.setHttpStatusCode(httpStatusCode);
	response.setNetworkReplyError(reply->error());
	response.setHeaders(reply->rawHeaderPairs());

	QByteArray const replyData = reply->readAll();
	if (!replyData.isEmpty())
	{
		QJsonParseError error;
		QJsonDocument const jsonDoc = QJsonDocument::fromJson(replyData, &error);

		if (error.error != QJsonParseError::NoError)
		{
			//Received not valid JSON response
			response.setError(true);
			response.setErrorReason(error.errorString());
		}
		else
		{
			response.setBody(jsonDoc);
		}
	}
	else
	{	// Create valid body which is empty
		response.setBody(QJsonDocument());
	}

	if (reply->error() != QNetworkReply::NoError)
	{
		QString errorReason = getReplyErrorReason(reply, response);
		response.setError(true);
		response.setErrorReason(errorReason);
	}
	return response;
}

void ProviderRestApi::setHeader(QNetworkRequest::KnownHeaders header, const QVariant& value)
{
	QVariant const headerValue = _networkRequestHeaders.header(header);
	if (headerValue.isNull())
	{
		_networkRequestHeaders.setHeader(header, value);
	}
	else
	{
		if (!headerValue.toString().contains(value.toString()))
		{
			_networkRequestHeaders.setHeader(header, headerValue.toString() + "," + value.toString());
		}
	}
}

void ProviderRestApi::setHeader(const QByteArray &headerName, const QByteArray &headerValue)
{
	_networkRequestHeaders.setRawHeader(headerName, headerValue);
}

void httpResponse::setHeaders(const QList<QNetworkReply::RawHeaderPair>& pairs)
{
	_responseHeaders.clear();
	for (const auto& [key, value] : pairs)
	{
		_responseHeaders[key] = value;
	}
}

QByteArray httpResponse::getHeader(const QByteArray& header) const
{
	return _responseHeaders.value(header);
}

bool ProviderRestApi::setCaCertificate(const QString& caFileName)
{
#ifndef QT_NO_SSL
	if (!QSslSocket::supportsSsl())
	{
		QString buildVersion = QSslSocket::sslLibraryBuildVersionString();
		QString runtimeVersion = QSslSocket::sslLibraryVersionString();

        if (buildVersion.isEmpty())
        {
            buildVersion = QStringLiteral("not available");
        }

        if (runtimeVersion.isEmpty())
        {
            runtimeVersion = QStringLiteral("not available");
        }

		Error(_log, "SSL support is compiled into Qt, but the underlying SSL libraries failed to load at runtime. "
		            "Built against: \"%s\", runtime version: \"%s\".",
		            QSTRING_CSTR(buildVersion),
		            QSTRING_CSTR(runtimeVersion));
		return false;
	}
#else
	Error(_log, "SSL support is entirely disabled in this build of Qt (QT_NO_SSL is defined).");
	return false;
#endif

	QFile caFile (caFileName);
	if (!caFile.open(QIODevice::ReadOnly))
	{
		Error(_log, "Unable to open CA-Certificate file: %s", QSTRING_CSTR(caFileName));
		return false;
	}

	// Load all PEM certificates from the bundle (handles concatenated/multi-cert bundles)
	QList<QSslCertificate> newCerts = QSslCertificate::fromDevice(&caFile, QSsl::Pem);
	caFile.close();

	if (newCerts.isEmpty())
	{
		Error(_log, "The file %s does not contain any valid SSL certificates", QSTRING_CSTR(caFileName));
		return false;
	}

	_caCertificates = newCerts;

	_requestSslConfiguration = QSslConfiguration::defaultConfiguration();
	QList<QSslCertificate> allowedCAs = _requestSslConfiguration.caCertificates();
	allowedCAs.append(_caCertificates);
	_requestSslConfiguration.setCaCertificates(allowedCAs);

	// Use Qt::UniqueConnection to prevent duplicate signal connections on repeated calls
	QObject::connect( _networkManager.get(), &QNetworkAccessManager::sslErrors, this, &ProviderRestApi::onSslErrors, Qt::UniqueConnection );
	return true;
}

void ProviderRestApi::acceptSelfSignedCertificates(bool isAccepted)
{
	_isSelfSignedCertificateAccepted = isAccepted;
}

void ProviderRestApi::setAlternateServerIdentity(const QString& serverIdentity)
{
	_serverIdentity = serverIdentity;
}

QString ProviderRestApi::getAlternateServerIdentity() const
{
	return _serverIdentity;
}

bool ProviderRestApi::checkServerIdentity(const QSslConfiguration& sslConfig) const
{
	bool isServerIdentified {false};

	// Perform common name validation
	QSslCertificate const serverCertificate = sslConfig.peerCertificate();
	QStringList const commonName = serverCertificate.subjectInfo(QSslCertificate::CommonName);
	if ( commonName.contains(getAlternateServerIdentity(), Qt::CaseInsensitive) )
	{
		isServerIdentified = true;
	}

	return isServerIdentified;
}

bool ProviderRestApi::matchesPinnedCertificate(const QSslCertificate& certificate)
{
	bool isMatching {false};

	QList const certificateInfos = certificate.subjectInfo(QSslCertificate::CommonName);

	if (certificateInfos.isEmpty())
	{
		return false;
	}
	QString const& identifier = certificateInfos.constFirst();
	QString const appDataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	QString const certDir = appDataDir + "/certificates";

	Debug (_log,"Directory used for pinned certificates: %s", QSTRING_CSTR(certDir));

	bool const isMkPath = QDir().mkpath(certDir);
	if (!isMkPath)
	{
		Error (_log,"Failed to create directory \"%s\" to store pinned certificates. 'Trust on first use' is rejected.", QSTRING_CSTR(certDir));
		return false;
	}

	QString const fileName(identifier + ".pem");
	QString const filePath(certDir + "/" + fileName);
	QFile file(filePath);

	if (file.open(QIODevice::ReadOnly))
	{
		QList const certificates = QSslCertificate::fromDevice(&file, QSsl::Pem);
		if (!certificates.isEmpty())
		{
			Debug (_log,"First used certificate \"%s\" loaded successfully", QSTRING_CSTR(fileName));
			QSslCertificate const& pinnedeCertificate = certificates.constFirst();
			if (pinnedeCertificate == certificate)
			{
				isMatching = true;
			}
		}
		else
		{
			Debug (_log,"Error reading first used certificate file: %s", QSTRING_CSTR(filePath));
		}
		file.close();
	}
	else
	{
		if (file.open(QIODevice::WriteOnly))
		{
			QByteArray const pemData = certificate.toPem();
			qint64 const bytesWritten = file.write(pemData);
			if (bytesWritten == pemData.size())
			{
				Debug (_log,"First used certificate saved to file: %s", QSTRING_CSTR(filePath));
				isMatching = true;
			}
			else
			{
				Debug (_log,"Error writing first used certificate file: %s", QSTRING_CSTR(filePath));
			}
			file.close();
		}
	}
	return isMatching;
}

bool ProviderRestApi::handleSslError(const QSslError& error, const QSslConfiguration& sslConfig)
{
	switch (error.error())
	{
		case QSslError::HostNameMismatch:
			if (checkServerIdentity(sslConfig))
			{
				return true;
			}
			break;
		case QSslError::SelfSignedCertificate:
			if (_isSelfSignedCertificateAccepted)
			{
				const QSslCertificate& certificate = error.certificate();
				if (matchesPinnedCertificate(certificate))
				{
					Debug(_log, "'Trust on first use' - Certificate received matches pinned certificate");
					return true;
				}
				Error(_log, "'Trust on first use' - Certificate received does not match pinned certificate");
			}
			break;
		default:
			break;
	}

	Debug(_log, "SSL Error occured: [%d] %s ", error.error(), QSTRING_CSTR(error.errorString()));
	return false;
}

void ProviderRestApi::onSslErrors(QNetworkReply* reply, const QList<QSslError>& errors)
{
	int ignoredErrorCount {0};
	for (const QSslError &error : errors)
	{
		if (handleSslError(error, reply->sslConfiguration()))
		{
			++ignoredErrorCount;
		}
	}

	if (ignoredErrorCount == errors.size())
	{
		reply->ignoreSslErrors();
	}
}
