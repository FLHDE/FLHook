#pragma once

#include <FLHook.hpp>
#include "plugin.h"

constexpr int LossInterval = 4;

namespace Plugins::ConnectionMonitor
{
	struct ConnectionData
	{
		// connection data
		std::list<uint> lossList;
		uint lastLoss = 0;
		uint averageLoss = 0;
		std::list<uint> pingList;
		uint averagePing = 0;
		//! Variation in minimal and maximum ping between client and server.
		uint pingFluctuation = 0;
		uint lastPacketsSent = 0;
		uint lastPacketsReceived = 0;
		uint lastPacketsDropped = 0;
		uint lags = 0;
		std::list<uint> objUpdateIntervalsList;
		mstime lastObjUpdate = 0;
		mstime lastObjTimestamp = 0;

		// exception
		bool exception = false;
		std::string exceptionReason;

		// Client Id (for when receiving data)
		uint client = 0;
	};

	struct ConnectionDataException final
	{
		ClientId client;
		bool isException;
		std::string reason;
	};

	// Inter plugin comms

	class ConnectionMonitorCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Connection Monitor";
		explicit ConnectionMonitorCommunicator(const std::string& plug);

		void PluginCall(ReceiveException, const ConnectionDataException&);
		void PluginCall(ReceiveData, ConnectionData&);
	};

	//! The struct that holds client info for this plugin
	struct MiscClientInfo final
	{
		bool lightsOn = false;
		bool shieldsDown = false;
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/connection_monitor.json"; }
		uint pingKick = 0;
		uint pingKickFrame = 120;
		uint fluctKick = 0;
		uint lossKick = 0;
		uint lossKickFrame = 120;
		uint lagKick = 0;
		uint lagDetectionFrame = 50;
		uint lagDetectionMin = 50;
		uint kickThreshold = 0;
		bool allowPing = true;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;

		// Other fields
		ReturnCode returncode = ReturnCode::Default;

		ConnectionData connections[MaxClientId + 1];

		ConnectionMonitorCommunicator* communicator = nullptr;
	};
}; // namespace Plugins::ConnectionMonitor

REFL_AUTO(type(Plugins::ConnectionMonitor::Config), field(pingKick), field(pingKickFrame), field(fluctKick), field(lossKick), field(lossKickFrame),
    field(lagKick), field(lagDetectionFrame), field(lagDetectionMin), field(kickThreshold), field(allowPing))
