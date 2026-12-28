#pragma once

#include <FLHook.hpp>

constexpr int LOSS_INTERVAL = 4;

namespace Plugins::ConnectionMonitor
{
	/** @brief What was measured for a player. */
	struct ConnectionData
	{
		std::list<uint> losses;
		uint lastLoss = 0;
		uint averageLoss = 0;
		std::list<uint> pingList;
		uint averagePing = 0;
		// The difference between the highest and the lowest ping
		uint pingFluctuation = 0;
		uint lastPacketsSent = 0;
		uint lastPacketsDropped = 0;
		uint lags = 0;
		std::list<uint> updateIntervals;
		mstime lastObjectUpdate = 0;
		mstime lastObjectTimestamp = 0;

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
		SETTING(maximumPing, "Players with a higher average ping are kicked, for example 400. In milliseconds, 0 switches it off.");

		uint pingTime = 120;
		SETTING(pingTime, "Over how many seconds the ping is measured.", Min(1));

		uint maximumFluctuation = 0;
		SETTING(maximumFluctuation, "Players whose ping goes up and down by more than this are kicked, for example 300. In milliseconds, 0 switches it off.");

		uint maximumLoss = 0;
		SETTING(maximumLoss, "Players who lose more than this percentage of their data are kicked, for example 10. 0 switches it off.");

		uint lossTime = 120;
		SETTING(lossTime, "Over how many seconds the lost data is measured.", Min(LOSS_INTERVAL));

		uint maximumLag = 0;
		SETTING(maximumLag, "Players are kicked if more than this percentage of their updates come late, for example 50. 0 switches it off.");

		uint lagUpdates = 50;
		SETTING(lagUpdates, "Over how many updates the lag is measured.");

		uint lagThreshold = 50;
		SETTING(lagThreshold, "How late an update has to be to count as lag, in milliseconds.");

		uint minimumServerLoad = 0;
		SETTING(minimumServerLoad, "Players are only kicked if the load of the server is at least this, in milliseconds.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;

		ReturnCode returnCode = ReturnCode::Default;

		ConnectionData connections[MAX_CLIENT_ID + 1];

		std::unique_ptr<ConnectionMonitorCommunicator> communicator;
	};
}; // namespace Plugins::ConnectionMonitor
