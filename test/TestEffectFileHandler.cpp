#include <effectengine/EffectFileHandler.h>

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

namespace {

bool write(const QString& path, const QByteArray& data)
{
	QFile file(path);
	return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QJsonObject gifEffect(const QString& name, const QString& file, const QByteArray& imageData)
{
	return {
		{ "name", name },
		{ "script", ":/effects/gif.py" },
		{ "imageData", QString::fromLatin1(imageData.toBase64()) },
		{ "args", QJsonObject{ { "imageSource", "file" }, { "file", file }, { "cropLeft", 0 }, { "cropTop", 0 },
			{ "cropRight", 0 }, { "cropBottom", 0 }, { "grayscale", false }, { "fps", 25 }, { "reverse", false } } }
	};
}

}

int main(int argc, char* argv[])
{
	//Initialize tracing pattern for QT logging
	setTracingLogPattern();

	QSharedPointer<Logger> log = Logger::getInstance("TestResult");
	Logger::setLogLevel(Logger::LogLevel::Info);

	QCoreApplication const app(argc, argv);

	bool ok = true;
	auto check = [&ok, &log](bool result, const char* text) {
		if (!result)
		{
			Error(log.data(), "Failed: %s", text);
			ok = false;
		}
		else
		{
			Info(log.data(), "Passed: %s", text);
		}
	};

	QTemporaryDir const root;
	QTemporaryDir const outside;
	const QString effects = root.path() + "/custom-effects/";
	const QString outsideFile = outside.path() + "/outside.py";
	check(QDir().mkpath(effects) && write(outsideFile, "pass\n") && write(effects + "own.py", "pass\n"), "test setup");

	const QByteArray definition = R"({"name":"%1","script":"%2","args":{"a":1}})";
	check(write(effects + "own.json", QString(definition).arg("Own", "own.py").toUtf8()), "test setup");
	check(write(effects + "outside.json", QString(definition).arg("Outside", outsideFile).toUtf8()), "test setup");
	check(write(effects + "relative.json", QString(definition).arg("Relative", QDir(effects).relativeFilePath(outsideFile)).toUtf8()), "test setup");

	EffectFileHandler::createInstance(root.path(), QJsonDocument());
	auto handler = EffectFileHandler::getInstance();

	auto hasEffect = [&handler](const QString& name) {
		for (const auto& effect : handler->getEffects())
		{
			if (effect.name == name) { return true; }
		}
		return false;
	};

	check(hasEffect("Own"), "a user effect with a script in the effect path is available");
	check(!hasEffect("Outside"), "an effect with a script outside of the effect path is not available");
	check(!hasEffect("Relative"), "an effect with a relative script outside of the effect path is not available");

	check(handler->isKnownScript(":/effects/gif.py"), "the script of an internal effect is known");
	check(handler->isKnownScript(effects + "own.py"), "the script of a user effect is known");
	check(!handler->isKnownScript(outsideFile), "any other script is not known");

	check(handler->saveEffect(gifEffect("Image", "image.gif", "GIF89a")).isEmpty(), "an effect with an image is saved");
	check(QFile::exists(effects + "image.gif"), "the image is saved");
	for (const auto* name : { "x.py", "x.json", "x.gif.py", "x" })
	{
		check(!handler->saveEffect(gifEffect("NoImage", name, "pass\n")).isEmpty(), "a file that is no image is refused");
		check(!QFile::exists(effects + name), "a file that is no image is not saved");
	}

	check(handler->saveEffect(gifEffect("Delete", outsideFile, "")).isEmpty(), "an effect without image data is saved");
	check(handler->deleteEffect("Delete").isEmpty() && !hasEffect("Delete"), "the effect is deleted");
	check(QFile::exists(outsideFile), "a file outside of the effect path is not deleted");

	EffectFileHandler::destroyInstance();

	return ok ? 0 : 1;
}
