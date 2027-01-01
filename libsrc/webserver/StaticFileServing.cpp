
#include "StaticFileServing.h"

#include "QtHttpHeader.h"
#include <utils/QStringUtils.h>

#include <QStringBuilder>
#include <QUrlQuery>
#include <QList>
#include <QPair>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QResource>

#include <exception>

namespace {

QByteArray fallbackMimeTypeForExtension(const QString &suffix)
{
	if (suffix == QStringLiteral("html") || suffix == QStringLiteral("htm"))
	{
		return QByteArrayLiteral("text/html; charset=utf-8");
	}
	if (suffix == QStringLiteral("css"))
	{
		return QByteArrayLiteral("text/css; charset=utf-8");
	}
	if (suffix == QStringLiteral("js") || suffix == QStringLiteral("mjs") || suffix == QStringLiteral("cjs"))
	{
		return QByteArrayLiteral("text/javascript; charset=utf-8");
	}
	if (suffix == QStringLiteral("json") || suffix == QStringLiteral("map"))
	{
		return QByteArrayLiteral("application/json; charset=utf-8");
	}
	if (suffix == QStringLiteral("svg"))
	{
		return QByteArrayLiteral("image/svg+xml");
	}
	if (suffix == QStringLiteral("png"))
	{
		return QByteArrayLiteral("image/png");
	}
	if (suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg"))
	{
		return QByteArrayLiteral("image/jpeg");
	}
	if (suffix == QStringLiteral("gif"))
	{
		return QByteArrayLiteral("image/gif");
	}
	if (suffix == QStringLiteral("ico"))
	{
		return QByteArrayLiteral("image/x-icon");
	}
	if (suffix == QStringLiteral("woff"))
	{
		return QByteArrayLiteral("font/woff");
	}
	if (suffix == QStringLiteral("woff2"))
	{
		return QByteArrayLiteral("font/woff2");
	}

	return QByteArrayLiteral("application/octet-stream");
}

QByteArray resolveMimeType(const QString &fileName, const QMimeDatabase *mimeDb)
{
	if (mimeDb != nullptr)
	{
		const QMimeType mime = mimeDb->mimeTypeForFile(fileName, QMimeDatabase::MatchExtension);

		#if ((QT_VERSION >= QT_VERSION_CHECK(5, 15, 0) && QT_VERSION < QT_VERSION_CHECK(5, 15, 11)) || \
			 (QT_VERSION >= QT_VERSION_CHECK(6, 2, 0) && QT_VERSION < QT_VERSION_CHECK(6, 5, 0)))
		// Workaround https://bugreports.qt.io/browse/QTBUG-97392 for affected Qt versions
		if (mime.name() == QStringLiteral("application/x-extension-html"))
		{
			return QByteArrayLiteral("text/html; charset=utf-8");
		}
		#endif

		const QByteArray mimeName = mime.name().toLocal8Bit();
		if (mime.isValid() && !mime.isDefault() && !mimeName.isEmpty() &&
			mime.name() != QStringLiteral("application/octet-stream"))
		{
			return mimeName;
		}
	}

	const QString suffix = QFileInfo(fileName).suffix().toLower();
	return fallbackMimeTypeForExtension(suffix);
}
}

StaticFileServing::StaticFileServing (QObject * parent)
	:  QObject   (parent)
	, _baseUrl ()
	, _cgi(this)
	, _log(Logger::getInstance("WEBSERVER"))
{
	Q_INIT_RESOURCE(WebConfig);

	_mimeDb = new QMimeDatabase;
}

StaticFileServing::~StaticFileServing ()
{
	delete _mimeDb;
}

void StaticFileServing::setBaseUrl(const QString& url)
{
	_baseUrl = url;
	_cgi.setBaseUrl(url);
}

void StaticFileServing::setSSDPDescription(const QString& desc)
{
	if(desc.isEmpty())
	{
		_ssdpDescription.clear();
	} else
	{
		_ssdpDescription = desc.toLocal8Bit();
	}
}

void StaticFileServing::printErrorToReply (QtHttpReply * reply, QtHttpReply::StatusCode code, const QString& errorMessage)
{
	reply->setStatusCode(code);
	reply->addHeader ("Content-Type", QByteArrayLiteral ("text/html"));
	QFile errorPageHeader(_baseUrl %  "/errorpages/header.html" );
	QFile errorPageFooter(_baseUrl %  "/errorpages/footer.html" );
	QFile errorPage      (_baseUrl %  "/errorpages/" % QString::number((int)code) % ".html" );

	if (errorPageHeader.open (QFile::ReadOnly))
	{
		QByteArray data = errorPageHeader.readAll();
		reply->appendRawData (data);
		errorPageHeader.close ();
	}

	if (errorPage.open (QFile::ReadOnly))
	{
		QByteArray data = errorPage.readAll();
		data = data.replace("{MESSAGE}", QString(errorMessage.toLocal8Bit()).toHtmlEscaped().toLocal8Bit() );
		reply->appendRawData (data);
		errorPage.close ();
	}
	else
	{
		reply->appendRawData (QString(QString::number(static_cast<int>(code)) + " - " + errorMessage.toLocal8Bit()).toHtmlEscaped().toLocal8Bit());
	}

	if (errorPageFooter.open (QFile::ReadOnly))
	{
		QByteArray data = errorPageFooter.readAll ();
		reply->appendRawData (data);
		errorPageFooter.close ();
	}
}

void StaticFileServing::onRequestNeedsReply (QtHttpRequest * request, QtHttpReply * reply)
{
	QString command = request->getCommand ();
	if (command == QStringLiteral ("GET"))
	{
		QString path = request->getUrl ().path ();
		QStringList uri_parts = QStringUtils::split(path,'/', QStringUtils::SplitBehavior::SkipEmptyParts);
		// special uri handling for server commands
		if ( ! uri_parts.empty() )
		{
			if(uri_parts.at(0) == "cgi")
			{
				uri_parts.removeAt(0);
				try
				{
					_cgi.exec(uri_parts, request, reply);
				}
				catch(std::exception &e)
				{
					Error(_log,"Exception while executing cgi %s :  %s", path.toStdString().c_str(), e.what());
					printErrorToReply (reply, QtHttpReply::StatusCode::InternalError, "script failed (" % path % ")");
				}
				return;
			}

			if(uri_parts.at(0) == "description.xml" && !_ssdpDescription.isNull())
			{
				reply->addHeader ("Content-Type", "text/xml");
				reply->appendRawData (_ssdpDescription);
				return;
			}
		}

		// Reject backslashes explicitly to avoid path-separator ambiguity across platforms
		if (path.contains(QLatin1Char('\\')))
		{
			printErrorToReply(reply, QtHttpReply::StatusCode::Forbidden, "Requested file: " % path);
			return;
		}

		// Resolve a path inside the document root, blocking ".." traversal and symlink escapes.
		// Qt resource roots (:/...) cannot contain OS symlinks, so lexical cleanPath suffices there.
		const bool isResourceRoot = _baseUrl.startsWith(QLatin1String(":/"));
		auto resolveContainedPath = [&](const QString& relPath) -> QString
		{
			const QString cleanRel = relPath.startsWith(QLatin1Char('/')) ? relPath.mid(1) : relPath;

			if (isResourceRoot)
			{
				const QString root = QDir::cleanPath(_baseUrl);
				const QString rootPrefix = root.endsWith(QLatin1Char('/')) ? root : (root + QLatin1Char('/'));
				const QString candidate = QDir::cleanPath(rootPrefix % cleanRel);
				if (candidate == root || candidate.startsWith(rootPrefix))
				{
					return candidate;
				}
				return {};
			}

			const QString root = QFileInfo(_baseUrl).canonicalFilePath();
			if (root.isEmpty())
			{
				return {};
			}
			const QString rootPrefix = root.endsWith(QLatin1Char('/')) ? root : (root + QLatin1Char('/'));
			const QString candidate = QFileInfo(rootPrefix % cleanRel).canonicalFilePath();
			if (candidate.isEmpty())
			{
				return {};
			}

			if (candidate == root || candidate.startsWith(rootPrefix))
			{
				return candidate;
			}
			return {};
		};

		QString resolvedPath = resolveContainedPath(path);
		if (resolvedPath.isEmpty())
		{
			printErrorToReply(reply, QtHttpReply::StatusCode::NotFound, "Requested file: " % path);
			return;
		}

		QFileInfo info(resolvedPath);
		if (info.isDir())
		{
			const QString indexRel = (path.isEmpty() || path == QLatin1String("/"))
				? QStringLiteral("index.html")
				: (path.endsWith(QLatin1Char('/')) ? path % QStringLiteral("index.html") : path % QStringLiteral("/index.html"));

			resolvedPath = resolveContainedPath(indexRel);
			if (resolvedPath.isEmpty())
			{
				printErrorToReply(reply, QtHttpReply::StatusCode::NotFound, "Requested file: " % path);
				return;
			}
		}

		// get static files
		QFile file(resolvedPath);
		if (file.exists())
		{
			if (file.open(QFile::ReadOnly))
			{
				QByteArray data = file.readAll();
				reply->addHeader("Content-Type", resolveMimeType(file.fileName(), _mimeDb));
				reply->appendRawData(data);
				file.close();
			}
			else
			{
				printErrorToReply(reply, QtHttpReply::StatusCode::Forbidden, "Requested file: " % path);
			}
		}
		else
		{
			printErrorToReply (reply, QtHttpReply::StatusCode::NotFound, "Requested file: " % path);
		}
	}
	else
	{
		printErrorToReply (reply, QtHttpReply::StatusCode::MethodNotAllowed,"Unhandled HTTP/1.1 method " % command);
	}
}
