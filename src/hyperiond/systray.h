#ifndef SYSTRAY_H
#define SYSTRAY_H

#ifdef Status
	#undef Status
#endif

#include <QSystemTrayIcon>
#include <QMenu>
#include <QWidget>
#include <QColorDialog>
#include <QCloseEvent>
#include <QSharedPointer>

#include <hyperion/HyperionIManager.h>
#include <QWeakPointer>
#include <events/EventHandler.h>

class HyperionDaemon;

class SysTray : public QSystemTrayIcon
{
	Q_OBJECT

public:
	explicit SysTray(HyperionDaemon* hyperiond);
	~SysTray() override;

private slots:

	void onIconActivated(QSystemTrayIcon::ActivationReason reason);

	void handleInstanceStateChange(InstanceState state, quint8 instance, const QString& name);

	void onWebserverPortChanged(quint16 port) { _webPort = port; }

#if defined(ENABLE_EFFECTENGINE)
	void onEffectListChanged();
#endif

private:
signals:
	void signalEvent(Event event);

private:
	void settings() const;
	void setAutorunState();

	void showColorDialog(quint8 instance);

	void setColor(quint8 instance, const QColor &color) const;
	void clearSource(quint8 instance) const;

#if defined(ENABLE_EFFECTENGINE)
	void setEffect(quint8 instance, const QString& effectName) const;
#endif

	void handleInstanceStarted(quint8 instance);
	void handleInstanceStopped(quint8 instance);

	QAction *createAction(const QString &text, const QString &iconPath, const std::function<void()> &method, QObject* parent = nullptr);

	// Helper Methods
	void setupConnections();
	void createBaseTrayMenu();


#ifdef _WIN32
	///
	/// @brief Checks whether Hyperion should start at Windows system start.
	/// @return True on success, otherwise false
	///
	bool getCurrentAutorunState();
#endif

#ifdef __APPLE__
	///
	/// @brief Checks whether Hyperion should start at macOS login (via a per-user LaunchAgent).
	/// @return True if autostart is enabled for this executable, otherwise false
	///
	bool getCurrentAutorunState();
#endif

	// Members
	HyperionDaemon* _hyperiond;
	QWeakPointer<HyperionIManager> _instanceManagerWeak;
	int _webPort = 8090;

	// UI Elements
	QMenu* _trayMenu;
	QMap<quint8, QMenu *> _instanceMenus; // Maps instance numbers to their menus

	// Actions
	QAction* _settingsAction;
	QAction* _suspendAction;
	QAction* _resumeAction;
	QAction* _restartAction;
	QAction* _quitAction;

#ifdef _WIN32
	QAction* _autorunAction;
#endif

#ifdef __APPLE__
	QAction* _autorunAction;
#endif

	QColorDialog _colorDlg;
	quint8 _colorDialogInstance = 0;
};

#endif // SYSTRAY_H
