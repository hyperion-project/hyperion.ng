#pragma once

// Qt includes
#include <QThread>
#include <QJsonObject>
#include <QSize>
#include <QImage>
#include <QPainter>

// Hyperion includes
#include <utils/Components.h>
#include <utils/Image.h>

#include <atomic>
#include <QScopedPointer>

class IHyperion;
class Logger;

class Effect : public QThread
{
	Q_OBJECT

public:

	friend class EffectModule;

	Effect(const QSharedPointer<IHyperion>& hyperionInstance
		, int priority
		, int timeout
		, const QString& script
		, const QString& name
		, const QJsonObject& args = QJsonObject()
		, const QString& imageData = ""
	);
	~Effect() override;

	void run() override;

	int getPriority() const { return _priority; }

	///
	/// @brief Set manual interruption to true,
	///        Note: DO NOT USE QThread::interruption!
	///
	void requestInterruption() { _interupt = true; } // NOSONAR - QThread::requestInterruption is not used to avoid confusion with the effect's own interruption mechanism

	///
	/// @brief Check an interruption was requested.
	///        This can come from requestInterruption()
	///        or the effect's timeout expiring.
	///
	/// @return    The flag state
	///
	bool isInterruptionRequested() const; // NOSONAR - QThread::requestInterruption is not used to avoid confusion with the effect's own interruption mechanism

	///
	/// @brief Get the remaining timeout, or indication it is endless
	///
	/// @return    The flag state
	///
	int getRemaining() const;


	QString getScript() const { return _script; }
	QString getName() const { return _name; }

	int getTimeout() const { return _timeout; }
	bool isEndless() const { return _isEndless; }

	QJsonObject getArgs() const { return _args; }

public slots:

	///
	/// @brief Stop the effect (triggers its interruption)
	///
	void stop();

signals:
	void setInput(int priority, const QVector<ColorRgb>& ledColors, int timeout_ms, bool clearEffect);
	void setInputImage(int priority, const Image<ColorRgb>& image, int timeout_ms, bool clearEffect);

private:
	bool setModuleParameters();
	void addImage();

	/// Hyperion instance pointer
	QWeakPointer<IHyperion> _hyperionWeak;

	const int _priority;

	const int _timeout;
	bool _isEndless;

	const QString _script;
	const QString _name;

	const QJsonObject _args;
	const QString _imageData;

	qint64 _endTime;

	/// Buffer for colorData
	QVector<ColorRgb> _colors;

		/// Logger instance
	QSharedPointer<Logger> _log;
	// Reflects whenever this effects should interrupt (timeout or external request)
	std::atomic<bool> _interupt{};

	QSize           _imageSize;
	QImage          _image;
	QScopedPointer<QPainter> _painter;
	QVector<QImage> _imageStack;

	double	_lowestUpdateIntervalInSeconds;
};
