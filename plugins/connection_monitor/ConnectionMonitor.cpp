/**
 * @date August, 2022
 * @author w0dk4
 * @defgroup ConnectionMonitor Connection Monitor
 * @brief
 * This plugin is used to provide connection data e.g. ping
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - ping - This shows connection data to the player.
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - getstats - Gets connection stats on all connected clients.
 * - kick <character> - Kicks the specified character.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * - ReceiveData - See function documentation below
 * - ReceiveException - See function documentation below
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin uses the "Tempban" plugin.
 */

#include "ConnectionMonitor.h"

namespace Plugins::ConnectionMonitor
{
	constexpr int KickTimer = 10;
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup ConnectionMonitor
	 * @brief Clears our connection data for the specified client.
	 */
	void ClearConData(ClientId client)
	{
		global->connections[client] = {};
	}

	/** @ingroup ConnectionMonitor
	 * @brief ClearClientInfo hook. Calls ClearConData().
	 */
	void ClearClientInfo(ClientId& client)
	{
		ClearConData(client);
	}

	/// A limit of 0 turns the check off.
	static void KickIfAbove(ClientId client, uint limit, uint value, std::list<uint>& measurements, const std::string& reason)
	{
		if (!limit || value <= limit)
			return;

		measurements.clear();
		AddKickLog(client, reason);
		TempBanManager::i()->AddTempBan(client, 60, stows(reason));
	}

	/** @ingroup ConnectionMonitor
	 * @brief Hook on TimerCheckKick. Checks clients's connections against a threshold and kicks them if they are above it.
	 */
	void TimerCheckKick()
	{
		if (CoreGlobals::c()->serverLoadInMs > global->config->minimumServerLoad)
		{
			// for all players
			struct PlayerData* playerData = nullptr;
			while ((playerData = Players.traverse_active(playerData)))
			{
				ClientId client = playerData->iOnlineId;
				if (client < 1 || client > MaxClientId)
					continue;

				const auto& config = *global->config;
				auto& con = global->connections[client];
				KickIfAbove(client, config.maximumLoss, con.averageLoss, con.lossList, "High loss");
				KickIfAbove(client, config.maximumPing, con.averagePing, con.pingList, "High ping");
				KickIfAbove(client, config.maximumFluctuation, con.pingFluctuation, con.pingList, "High ping fluctuation");
				KickIfAbove(client, config.maximumLag, con.lags, con.objUpdateIntervalsList, "High lag");
			}
		}

		// Are there accounts connected with client Ids greater than max player
		// count? If so, kick them as FLServer is buggy and will use high client Ids
		// but will not allow character selection on them.
		for (uint client = Players.GetMaxPlayerCount() + 1; client <= MaxClientId; client++)
		{
			if (Players[client].iOnlineId)
			{
				if (CAccount* acc = Players.FindAccountFromClientID(client))
				{
					acc->ForceLogout();
					Players.logout(client);
				}
			}
		}
	}

	/** @ingroup ConnectionMonitor
	 * @brief Update average ping data.
	 */
	void TimerUpdatePingData()
	{
		// for all players
		struct PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;
			const auto connectionInfo = Hk::Admin::GetConnectionStats(client);
			if (client < 1 || client > MaxClientId || ClientInfo[client].tmF1TimeDisconnect || connectionInfo.has_error())
				continue;

			auto& con = global->connections[client];

			///////////////////////////////////////////////////////////////
			// update ping data
			if (con.pingList.size() >= global->config->pingTime)
			{
				// calculate average ping and ping fluctuation
				unsigned int lastPing = 0;
				con.averagePing = 0;
				con.pingFluctuation = 0;
				for (const auto& ping : con.pingList)
				{
					con.averagePing += ping;
					if (lastPing != 0)
					{
						con.pingFluctuation += static_cast<uint>(sqrt(pow(static_cast<float>(ping) - static_cast<float>(lastPing), 2)));
					}
					lastPing = ping;
				}

				con.pingFluctuation /= con.pingList.size();
				con.averagePing /= con.pingList.size();
			}

			// remove old pingdata
			while (con.pingList.size() >= global->config->pingTime)
				con.pingList.pop_back();

			con.pingList.push_front(connectionInfo->dwRoundTripLatencyMS);
		}
	}

	/** @ingroup ConnectionMonitor
	 * @brief Update average loss data.
	 */
	void TimerUpdateLossData()
	{
		// for all players
		float lossPercentage = 0;
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;
			if (client < 1 || client > MaxClientId)
				continue;

			if (ClientInfo[client].tmF1TimeDisconnect)
				continue;

			const auto connectionInfo = Hk::Admin::GetConnectionStats(client);
			if (connectionInfo.has_error())
				continue;
			const auto& connInfo = connectionInfo.value();

			auto& con = global->connections[client];

			///////////////////////////////////////////////////////////////
			// update loss data
			if (con.lossList.size() >= (global->config->lossTime / LossInterval))
			{
				// calculate average loss
				con.averageLoss = 0;
				for (const auto& loss : con.lossList)
					con.averageLoss += loss;

				con.averageLoss /= con.lossList.size();
			}

			// remove old lossdata
			while (con.lossList.size() >= (global->config->lossTime / LossInterval))
				con.lossList.pop_back();

			// sum of Drops = Drops guaranteed + drops non-guaranteed
			const uint newDrops = (connInfo.dwPacketsRetried + connInfo.dwPacketsDropped) - con.lastPacketsDropped;

			// % of Packets Lost = Drops / (sent+received) * 100
			if (const uint newSent = (connInfo.dwPacketsSentGuaranteed + connInfo.dwPacketsSentNonGuaranteed) - con.lastPacketsSent;
			    newSent > 0) // division by zero check
				lossPercentage = static_cast<float>(newDrops) / static_cast<float>(newSent) * 100.0f;
			else
				lossPercentage = 0.0;

			lossPercentage = std::min<float>(lossPercentage, 100);

			// add last loss to List lossList and put current value into lastLoss
			con.lossList.push_front(con.lastLoss);
			con.lastLoss = static_cast<uint>(lossPercentage);

			// Fill new ClientInfo-variables with current values
			con.lastPacketsSent = connInfo.dwPacketsSentGuaranteed + connInfo.dwPacketsSentNonGuaranteed;
			con.lastPacketsDropped = connInfo.dwPacketsRetried + connInfo.dwPacketsDropped;
		}
	}

	/** @ingroup ConnectionMonitor
	 * @brief Hook on PlayerLaunch. Sets lastObjUpdate to 0.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& ship, ClientId& client)
	{
		global->connections[client].lastObjUpdate = 0;
	}

	/** @ingroup ConnectionMonitor
	 * @brief Hook on SPObjUpdate. Updates timestamps for lag detection.
	 */
	void SPObjUpdate(struct SSPObjUpdateInfo const& ui, ClientId& client)
	{
		// lag detection
		if (const auto ins = Hk::Client::GetInspect(client); ins.has_error())
			return; // ??? 8[

		const mstime timeNow = Hk::Time::GetUnixMiliseconds();
		const auto timestamp = static_cast<mstime>(ui.dTimestamp * 1000);

		auto& con = global->connections[client];

		if (global->config->lagUpdates && con.lastObjUpdate && (Hk::Client::GetEngineState(client) != ES_TRADELANE) && (ui.cState != 7))
		{
			const auto timeDiff = static_cast<uint>(timeNow - con.lastObjUpdate);
			const auto timestampDiff = static_cast<uint>(timestamp - con.lastObjTimestamp);
			auto diff = static_cast<int>(sqrt(pow(static_cast<long double>(static_cast<int>(timeDiff) - static_cast<int>(timestampDiff)), 2)));
			diff -= CoreGlobals::c()->serverLoadInMs;
			diff = std::max(diff, 0);

			uint perc = 0;
			if (timestampDiff != 0)
				perc = static_cast<uint>(static_cast<float>(diff) / static_cast<float>(timestampDiff) * 100.0f);
			else
				perc = 0;

			if (con.objUpdateIntervalsList.size() >= global->config->lagUpdates)
			{
				uint lags = 0;
				for (const auto& iv : con.objUpdateIntervalsList)
				{
					if (iv > global->config->lagThreshold)
						lags++;
				}

				con.lags = (lags * 100) / global->config->lagUpdates;
				while (con.objUpdateIntervalsList.size() >= global->config->lagUpdates)
					con.objUpdateIntervalsList.pop_front();
			}

			con.objUpdateIntervalsList.push_back(perc);
		}

		con.lastObjUpdate = timeNow;
		con.lastObjTimestamp = timestamp;
	}

	/** @ingroup ConnectionMonitor
	 * @brief Gets called when the player types /ping
	 */
	void UserCmdPing(ClientId client)
	{
		uint clientTarget = client;

		std::wstring response = L"Ping";

		// If they have a target selected, and that target is a player, get their target's ping instead
		if (auto target = Hk::Player::GetTarget(client); target.has_value())
		{
			const auto id = Hk::Client::GetClientIdByShip(target.value());
			if (id.has_value() && Hk::Client::IsValidClientID(id.value()))
			{
				clientTarget = id.value();
				response += L" (target)";
			}
		}

		const auto& con = global->connections[clientTarget];

		response += L": ";
		if (con.pingList.size() < global->config->pingTime)
			response += L"n/a Fluct: n/a ";
		else
		{
			response += std::to_wstring(con.averagePing);
			response += L"ms ";
			if (global->config->maximumPing > 0)
			{
				response += L"(Max: ";
				response += std::to_wstring(global->config->maximumPing);
				response += L"ms) ";
			}
			response += L"Fluct: ";
			response += std::to_wstring(con.pingFluctuation);
			response += L"ms ";
			if (global->config->maximumFluctuation > 0)
			{
				response += L"(Max: ";
				response += std::to_wstring(global->config->maximumFluctuation);
				response += L"ms) ";
			}
		}

		response += L"Loss: ";
		if (con.lossList.size() < (global->config->lossTime / LossInterval))
			response += L"n/a ";
		else
		{
			response += std::to_wstring(con.averageLoss);
			response += L"% ";
			if (global->config->maximumLoss > 0)
			{
				response += L"(Max: ";
				response += std::to_wstring(global->config->maximumLoss);
				response += L"%) ";
			}
		}

		response += L"Lag: ";
		if (con.objUpdateIntervalsList.size() < global->config->lagUpdates)
			response += L"n/a";
		else
		{
			response += std::to_wstring(con.lags);
			response += L"% ";
			if (global->config->maximumLag > 0)
			{
				response += L"(Max: ";
				response += std::to_wstring(global->config->maximumLag);
				response += L"%)";
			}
		}

		// Send the message to the user
		PrintUserCmdText(client, response);
	}

	const std::vector commands = {
	    PlayerCommand(L"/ping", L"", UserCmdPing, L"Gets the ping of your current target, if you have no player as a target it will return your ping."),
	};

	/** @ingroup ConnectionMonitor
	 * @brief Receive Exception from inter-plugin communication.
	 */
	void ReceiveExceptionData(const ConnectionDataException& exc)
	{
		global->connections[exc.client].exception = exc.isException;
		global->connections[exc.client].exceptionReason = exc.reason;
		if (!global->connections[exc.client].exception)
			ClearConData(exc.client);
	}

	/** @ingroup ConnectionMonitor
	 * @brief Receive Connection data from inter-plugin communication.
	 */
	void ReceiveConnectionData(ConnectionData& cd)
	{
		cd.averageLoss = global->connections[cd.client].averageLoss;
		cd.averagePing = global->connections[cd.client].averagePing;
		cd.lags = global->connections[cd.client].lags;
		cd.pingFluctuation = global->connections[cd.client].pingFluctuation;
	}

	/** @ingroup ConnectionMonitor
	 * @brief Admin command to get the connection stats of all players
	 */
	void AdminCmdGetStats(CCmds* admin)
	{
		struct PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;
			if (Hk::Client::IsInCharSelectMenu(client))
				continue;

			CDPClientProxy* cdpClient = clientProxyArray[client - 1];
			if (!cdpClient)
				continue;

			auto& con = global->connections[client];

			auto saturation = static_cast<int>(cdpClient->GetLinkSaturation() * 100);
			int txqueue = cdpClient->GetSendQSize();
			const auto name = wstos(Hk::Client::GetCharacterNameByID(client).value());
			admin->Print(std::format("charname={} clientid={} loss={} lag={} pingfluct={} saturation={} txqueue={}\n",
			                 name,
			                 client,
			                 con.averageLoss,
			                 con.lags,
			                 con.pingFluctuation,
			                 saturation,
			                 txqueue),
			    std::format("{} ({}): {}% loss, {}% lag, {} ms ping fluctuation, {}% saturation, {} packets waiting",
			        name,
			        client,
			        con.averageLoss,
			        con.lags,
			        con.pingFluctuation,
			        saturation,
			        txqueue));
		}
		admin->Ok();
	}

	/** @ingroup ConnectionMonitor
	 * @brief Replaces the kick command of FLHook, to also log out players whose connection hangs.
	 */
	void AdminCmdKick(CCmds* admin, const CharacterName& player, const std::optional<Text>& reason)
	{
		// Only a player who is still there can read a reason
		const auto account = Hk::Client::GetAccountByCharName(player);
		if (account.has_error() || reason)
		{
			if (const auto kicked = Hk::Player::KickReason(player, reason.value_or(Text {})); kicked.has_error())
				admin->PrintError(kicked.error());
			else
				admin->Ok();
			return;
		}

		account.value()->ForceLogout();
		admin->Ok();

		// If the client is still active then force the disconnect.
		if (const auto client = Hk::Client::GetClientIdFromAccount(account.value()); client.has_value())
		{
			admin->Print(std::format("Forcing logout on client={}", client.value()), "The player did not answer, so the connection was closed.");
			Players.logout(client.value());
		}
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_OTHER, L"getstats", L"", AdminCmdGetStats, L"Shows the ping, the loss and the lag of all players."),
	    AdminCommand(RIGHT_KICKBAN, L"kick", L"<player> [reason]", AdminCmdKick, L"Disconnects a player from the server."),
	};

	/** @ingroup ConnectionMonitor
	 * @brief Exposes functions for inter-plugin communication.
	 */
	ConnectionMonitorCommunicator::ConnectionMonitorCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->ReceiveData = ReceiveConnectionData;
		this->ReceiveException = ReceiveExceptionData;
	}

	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);

		// check for logged in players and reset their connection data
		struct PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			if (ClientId client = playerData->iOnlineId; client < 1 || client > MaxClientId)
				continue;

			ClearConData(playerData->iOnlineId);
		}
	}

	const std::vector<Timer> timers = {
	    {TimerUpdatePingData, 1, 0},
	    {TimerUpdateLossData, LossInterval, 0},
	};

} // namespace Plugins::ConnectionMonitor

using namespace Plugins::ConnectionMonitor;

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name(ConnectionMonitorCommunicator::pluginName);
	pi->shortName("connection_monitor");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->timers(&timers);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__TimerCheckKick, &TimerCheckKick);
	pi->emplaceHook(HookedCall::IServerImpl__SPObjUpdate, &SPObjUpdate);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);

	// Register plugin for IPC
	global->communicator = new ConnectionMonitorCommunicator(ConnectionMonitorCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
