#pragma once

#include <FLHook.hpp>

constexpr int LossInterval = 4;

namespace Plugins::ConnectionMonitor
{
	/** @brief What was measured for a player. */
	struct ConnectionData
	{
		std::list<uint> lossList;
		uint lastLoss = 0;
		uint averageLoss = 0;
		std::list<uint> pingList;
		uint averagePing = 0;
		// The difference between the highest and the lowest ping
		uint pingFluctuation = 0;
		uint lastPacketsSent = 0;
		uint lastPacketsDropped = 0;
		uint lags = 0;
		std::list<uint> objUpdateIntervalsList;
		mstime lastObjUpdate = 0;
		mstime lastObjTimestamp = 0;

		// When another plugin asks: about whom
		uint client = 0;
	};

	/** @brief Tells other plugins about the connections of players. */
	class ConnectionMonitorCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Connection Monitor";
		explicit ConnectionMonitorCommunicator(const std::string& plug);

		/** @brief Tells another plugin about the connection of a player. */
		void PluginCall(ReceiveData, ConnectionData&);
	};

	/** @brief The settings of the plugin. */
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
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;

		ReturnCode returnCode = ReturnCode::Default;

		ConnectionData connections[MaxClientId + 1];

		ConnectionMonitorCommunicator* communicator = nullptr;
	};
}; // namespace Plugins::ConnectionMonitor

REFL_AUTO(type(Plugins::ConnectionMonitor::Config),
    field(maximumPing, AttrHelp("Players with a higher average ping are kicked, for example 400. In milliseconds, 0 switches it off.")),
    field(pingTime, AttrMin {1u}, AttrHelp("Over how many seconds the ping is measured.")),
    field(
        maximumFluctuation, AttrHelp("Players whose ping goes up and down by more than this are kicked, for example 300. In milliseconds, 0 switches it off.")),
    field(maximumLoss, AttrHelp("Players who lose more than this percentage of their data are kicked, for example 10. 0 switches it off.")),
    field(lossTime, AttrMin {static_cast<uint>(LossInterval)}, AttrHelp("Over how many seconds the lost data is measured.")),
    field(maximumLag, AttrHelp("Players are kicked if more than this percentage of their updates come late, for example 50. 0 switches it off.")),
    field(lagUpdates, AttrHelp("Over how many updates the lag is measured.")),
    field(lagThreshold, AttrHelp("How late an update has to be to count as lag, in milliseconds.")),
    field(minimumServerLoad, AttrHelp("Players are only kicked if the load of the server is at least this, in milliseconds.")));
