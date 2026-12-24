#pragma once

#include <FLHook.hpp>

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
		uint maximumPing = 0;
		uint pingTime = 120;
		uint maximumFluctuation = 0;
		uint maximumLoss = 0;
		uint lossTime = 120;
		uint maximumLag = 0;
		uint lagUpdates = 50;
		uint lagThreshold = 50;
		uint minimumServerLoad = 0;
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

REFL_AUTO(type(Plugins::ConnectionMonitor::Config),
    field(maximumPing, AttrHelp("Players with a higher average ping are kicked, for example 400. In milliseconds, 0 switches it off.")),
    field(pingTime, AttrHelp("Over how many seconds the ping is measured.")),
    field(
        maximumFluctuation, AttrHelp("Players whose ping goes up and down by more than this are kicked, for example 300. In milliseconds, 0 switches it off.")),
    field(maximumLoss, AttrHelp("Players who lose more than this percentage of their data are kicked, for example 10. 0 switches it off.")),
    field(lossTime, AttrHelp("Over how many seconds the lost data is measured.")),
    field(maximumLag, AttrHelp("Players are kicked if more than this percentage of their updates come late, for example 50. 0 switches it off.")),
    field(lagUpdates, AttrHelp("Over how many updates the lag is measured.")),
    field(lagThreshold, AttrHelp("How late an update has to be to count as lag, in milliseconds.")),
    field(minimumServerLoad, AttrHelp("Players are only kicked if the load of the server is higher than this, in milliseconds.")),
    field(allowPing, AttrHelp("Lets players use /ping to see how good their connection is.")));
