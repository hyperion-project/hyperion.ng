#pragma once

#include <QObject>
#include <QJsonDocument>
#include <QSharedPointer>
#include <QList>
#include <QSize>
#include <QString>
#include <QVector>

#include <utils/ColorRgb.h>
#include <utils/Components.h>
#include <utils/Image.h>
#include <utils/settings.h>

#include <hyperion/PriorityMuxer.h>

///
/// @brief Minimal interface of a Hyperion instance.
///
/// Libraries which only need to interact with an instance (blackborder, effectengine, forwarder, leddevice, ...)
/// depend on this interface instead of the full Hyperion implementation (target "hyperion").
///
class IHyperion : public QObject
{
	Q_OBJECT
public:
	explicit IHyperion(QObject* parent = nullptr);
	~IHyperion() override;

	/// @return The index of this instance
	virtual quint8 getInstanceIndex() const = 0;

	/// @return The size of the LED grid layout
	virtual QSize getLedGridSize() const = 0;

	/// @return The priority muxer of this instance
	virtual QSharedPointer<PriorityMuxer> getMuxerInstance() = 0;

	/// @return The configuration of the given settings type
	virtual QJsonDocument getSetting(settings::type type) const = 0;

	/// @brief Add or update a smoothing configuration
	/// @return The id of the smoothing configuration
	virtual unsigned updateSmoothingConfig(unsigned id, int settlingTime_ms = 200, double ledUpdateFrequency_hz = 25.0, unsigned updateDelay = 0) = 0;

public slots:
	/// @brief Re-send the latest LED values to the device
	virtual void refreshUpdate() const = 0;

	/// @return The number of LEDs
	virtual int getLedCount() const = 0;

	/// @return The latch time of the LED device in ms
	virtual int getLatchTime() const = 0;

	/// @brief Register an input with the priority muxer
	virtual void registerInput(int priority, hyperion::Components component, const QString& origin = "System", const QString& owner = "", unsigned smooth_cfg = 0) = 0;

	/// @brief Set LED colors for the given priority
	virtual bool setInput(int priority, const QVector<ColorRgb>& ledColors, int timeout_ms = PriorityMuxer::ENDLESS, bool clearEffect = true) = 0;

	/// @brief Set an image for the given priority
	virtual bool setInputImage(int priority, const Image<ColorRgb>& image, int64_t timeout_ms = PriorityMuxer::ENDLESS, bool clearEffect = true) = 0;

	/// @brief Clear the given priority
	virtual bool clear(int priority, bool forceClearAll = false) = 0;

	/// @return The list of active priorities
	virtual QList<int> getActivePriorities() const = 0;

	/// @brief Get the image scan area (0..1) of a LED
	/// @return True on success
	virtual bool getLedScanParameters(size_t led, double& hscanBegin, double& hscanEnd, double& vscanBegin, double& vscanEnd) const = 0;

	/// @return The currently visible priority
	virtual int getCurrentPriority() const = 0;

	/// @return The input info of the given priority
	virtual PriorityMuxer::InputInfo getPriorityInfo(int priority) const = 0;

	/// @return The state of a component (-1 if the component is unknown)
	virtual int isComponentEnabled(hyperion::Components comp) const = 0;

	/// @brief Set the state of a component
	virtual void setNewComponentState(hyperion::Components component, bool state) = 0;

signals:
	/// Emitted when a priority channel is actively cleared
	void channelCleared(int priority);

	/// Emitted when all priority channels are actively cleared
	void allChannelsCleared();

	/// Emitted whenever a user requests a component state change
	void compStateChangeRequest(hyperion::Components component, bool enabled);

	/// Emitted when a new system proto image should be forwarded
	void forwardSystemProtoMessage(const QString&, const Image<ColorRgb>&);

	/// Emitted when a new V4L proto image should be forwarded
	void forwardV4lProtoMessage(const QString&, const Image<ColorRgb>&);

	/// Emitted when a new audio proto image should be forwarded
	void forwardAudioProtoMessage(const QString&, const Image<ColorRgb>&);

	/// Emitted when a new Flat-/Proto-Buffer image should be forwarded
	void forwardBufferMessage(const QString&, const Image<ColorRgb>&);

	/// Emitted whenever a config part changed
	void settingsChanged(settings::type type, const QJsonDocument& data);
};
