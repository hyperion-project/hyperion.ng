#ifndef JSONAPISUBSCRIPTION_H
#define JSONAPISUBSCRIPTION_H

#include <HyperionConfig.h> // Required to determine the cmake options

#include <QMap>
#include <QString>

#include <api/JsonApiAuthorization.h>


class Subscription {
public:
	enum Type {
		Unknown,
		AdjustmentUpdate,
		ComponentsUpdate,
		EffectsUpdate,
		EventUpdate,
		ImageToLedMappingUpdate,
		ImageUpdate,
		InstanceUpdate,
		LedColorsUpdate,
		LedsUpdate,
		LogMsgUpdate,
		PrioritiesUpdate,
		SettingsUpdate,
		TokenUpdate,
		VideomodeUpdate
	};

	static QString toString(Type type) {
		switch (type) {
		case AdjustmentUpdate: return "adjustment-update";
		case ComponentsUpdate: return "components-update";
		case EffectsUpdate: return "effects-update";
		case EventUpdate: return "event-update";
		case ImageToLedMappingUpdate: return "imageToLedMapping-update";
		case ImageUpdate: return "ledcolors-imagestream-update";
		case InstanceUpdate: return "instance-update";
		case LedColorsUpdate: return "ledcolors-ledstream-update";
		case LedsUpdate: return "leds-update";
		case LogMsgUpdate: return "logmsg-update";
		case PrioritiesUpdate: return "priorities-update";
		case SettingsUpdate: return "settings-update";
		case TokenUpdate: return "token-update";
		case VideomodeUpdate: return "videomode-update";
		default: return "unknown";
		}
	}

	static bool isInstanceSpecific(Type type) {
		switch (type) {
		case AdjustmentUpdate:
		case ComponentsUpdate:
		case EffectsUpdate:
		case ImageToLedMappingUpdate:
		case ImageUpdate:
		case LedColorsUpdate:
		case LedsUpdate:
		case PrioritiesUpdate:
		case SettingsUpdate:
		return true;
		case EventUpdate:
		case InstanceUpdate:
		case LogMsgUpdate:
		case TokenUpdate:
		case VideomodeUpdate:
		default:
		return false;
		}
	}
};

class JsonApiSubscription {
public:

	JsonApiSubscription()
		: cmd(Subscription::Unknown),
		  isAll(false),
		  authorization(Authorization::Admin)
	{}

	JsonApiSubscription(Subscription::Type cmd, bool isAll, Authorization::Type authorization = Authorization::Admin)
		: cmd(cmd),
		  isAll(isAll),
		  authorization(authorization)
	{}

	Subscription::Type getSubscription() const { return cmd; }
	bool isPartOfAll() const { return isAll; }
	Authorization::Type getAuthorization() const { return authorization; }

	QString toString() const {
		return Subscription::toString(cmd);
	}

	Subscription::Type cmd;
	bool isAll;
	Authorization::Type authorization;
};

typedef QMap<QString, JsonApiSubscription> SubscriptionLookupMap;

class ApiSubscriptionRegister {
public:

	static const SubscriptionLookupMap& getSubscriptionLookup() {
		static const SubscriptionLookupMap subscriptionLookup {
			// Lookup                           | Subscription Command                 | All  | Authorization
			{ {"adjustment-update"},            { Subscription::AdjustmentUpdate,        true,  Authorization::No    } },
			{ {"components-update"},            { Subscription::ComponentsUpdate,        true,  Authorization::No    } },
			{ {"effects-update"},               { Subscription::EffectsUpdate,           true,  Authorization::No    } },
			{ {"event-update"},                 { Subscription::EventUpdate,             true,  Authorization::No    } },
			{ {"imageToLedMapping-update"},     { Subscription::ImageToLedMappingUpdate, true,  Authorization::No    } },
			{ {"ledcolors-imagestream-update"}, { Subscription::ImageUpdate,             false, Authorization::No    } },
			{ {"ledcolors-ledstream-update"},   { Subscription::LedColorsUpdate,         false, Authorization::No    } },
			{ {"instance-update"},              { Subscription::InstanceUpdate,          true,  Authorization::No    } },
			{ {"leds-update"},                  { Subscription::LedsUpdate,              true,  Authorization::No    } },
			{ {"logmsg-update"},                { Subscription::LogMsgUpdate,            false, Authorization::Admin } },
			{ {"priorities-update"},            { Subscription::PrioritiesUpdate,        true,  Authorization::No    } },
			{ {"settings-update"},              { Subscription::SettingsUpdate,          true,  Authorization::Admin } },
			{ {"token-update"},                 { Subscription::TokenUpdate,             true,  Authorization::Admin } },
			{ {"videomode-update"},             { Subscription::VideomodeUpdate,         true,  Authorization::No    } }
		};
		return subscriptionLookup;
	}

	static JsonApiSubscription getSubscriptionInfo(const QString& subscription) {
		return getSubscriptionLookup().value({subscription});
	}
};

#endif // JSONAPISUBSCRIPTION_H
