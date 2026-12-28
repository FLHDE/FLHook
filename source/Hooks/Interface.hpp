#pragma once
#include "Global.hpp"
#include "Diagnostics/PerformanceTimer.hpp"

/* The game calls the functions in the folders Client and Server instead of its own ones: those of IClientImpl to send something to a client, and those of
 * IServerImpl when something comes from a client. The folder Engine has the hooks for what the game does inside of itself.
 *
 * Most of them only write the call to the debug log, call the plugins, the function of the game, and then the plugins again. They are listed in
 * ClientInterface.cpp and ServerInterface.cpp. Where FLHook itself has something to do, the function is in the file of its topic. */

/**
 * @brief Writes the value of an argument for the debug log. Structs and lists are not written out.
 * @param value The value.
 * @return The text.
 */
template<typename T>
std::string ToLogText(const T& value)
{
	if constexpr (std::is_same_v<T, bool> || std::is_floating_point_v<T>)
		return std::format("{}", value);
	else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
		return std::to_string(static_cast<int64_t>(value));
	else if constexpr (std::is_convertible_v<T, const char*>)
		return value ? value : "";
	else if constexpr (std::is_convertible_v<T, const wchar_t*>)
		return value ? ToNarrow(value) : "";
	else if constexpr (std::is_pointer_v<T>)
		return std::format("{}", static_cast<const void*>(value));
	else
		return "...";
}

/**
 * @brief Writes a call to the debug log. Use LOG_CALL(client, shipId) to log "FunctionName(client = 1, shipId = 2)".
 * @param function The name of the function.
 * @param names The names of the arguments, separated by commas.
 * @param args The values of the arguments.
 */
template<typename... Args>
void LogCall(const char* function, const char* names, const Args&... args)
{
	if (!IsDebugLogUsed())
		return;

	std::istringstream nameStream(names);
	std::string text;
	for (const auto& value : {ToLogText(args)...})
	{
		std::string name;
		std::getline(nameStream >> std::ws, name, ',');
		text += std::format("{}{} = {}", text.empty() ? "" : ", ", name, value);
	}
	AddLog(LogType::Normal, LogLevel::Debug, std::format("{}({})", function, text));
}

/** @brief Writes a call of the current function to the debug log. The arguments are those of the function. */
#define LOG_CALL(...) LogCall(__FUNCTION__, #__VA_ARGS__, __VA_ARGS__)

/**
 * @brief Calls a function of the server, and logs if it takes long. An exception is logged as well.
 * @param onException What is done after an exception. The call follows.
 */
#define CALL_SERVER_OR(onException, ...)                                                                         \
	{                                                                                                            \
		static PerformanceTimer timer(__FUNCTION__, 100);                                                        \
		timer.Start();                                                                                           \
		TRY_HOOK                                                                                                 \
		{                                                                                                        \
			__VA_ARGS__;                                                                                         \
		}                                                                                                        \
		CATCH_HOOK({                                                                                             \
			AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in {} on server call", __FUNCTION__)); \
			onException;                                                                                         \
		})                                                                                                       \
		timer.Stop();                                                                                            \
	}

/** @brief Calls a function of the server, and logs if it takes long. An exception is logged as well, and does nothing else. */
#define CALL_SERVER(...) CALL_SERVER_OR((void)0, __VA_ARGS__)

/** @brief Leaves the current function if the player is about to leave the server. The function needs an argument with the name client. */
#define CHECK_FOR_DISCONNECT                                                                                                   \
	if (ClientInfo[client].isDisconnected)                                                                                     \
	{                                                                                                                          \
		AddLog(LogType::Normal, LogLevel::Err, std::format("Ignoring disconnected client in {} id={}", __FUNCTION__, client)); \
		return;                                                                                                                \
	}

namespace IServerImplHook
{
	/** @brief A function of the server that FLHook replaces. */
	struct ServerFunction
	{
		FARPROC function;
		long offset; // in the table of functions of the object Server
	};
	extern const std::vector<ServerFunction> functions;

	// Server.cpp

	/**
	 * @brief Called when the server starts.
	 * @param startupInfo What the server was started with.
	 * @return What the server returns.
	 */
	bool __stdcall Startup(SStartupInfo const& startupInfo);

	/**
	 * @brief Called again and again while the server runs.
	 * @return What the server returns.
	 */
	int __stdcall Update();

	/** @brief Called when the server stops. */
	void __stdcall Shutdown();

	// Connection.cpp

	/**
	 * @brief Called when somebody connects to the server.
	 * @param client The player.
	 */
	void __stdcall OnConnect(ClientId client);

	/**
	 * @brief Called when a player logs in to an account.
	 * @param loginInfo The account.
	 * @param client The player.
	 */
	void __stdcall Login(SLoginInfo const& loginInfo, ClientId client);

	/**
	 * @brief Called when a player leaves the server.
	 * @param client The player.
	 * @param connection How the connection has ended.
	 */
	void __stdcall DisConnect(ClientId client, EFLConnection connection);

	// Character.cpp

	/**
	 * @brief Called when a player opens the character menu.
	 * @param client The player.
	 * @param unknown1 Not known.
	 */
	void __stdcall CharacterInfoReq(ClientId client, bool unknown1);

	/**
	 * @brief Called when a player selects a character.
	 * @param characterId The file of the character.
	 * @param client The player.
	 */
	void __stdcall CharacterSelect(CHARACTER_ID const& characterId, ClientId client);

	// Chat.cpp

	/**
	 * @brief Called when a player sends a chat message.
	 * @param from Who has written it.
	 * @param size The size of the text in bytes.
	 * @param rdlReader The text, in the format of the game.
	 * @param to Who it is for.
	 * @param unknown1 Not known.
	 */
	void __stdcall SubmitChat(CHAT_ID from, ulong size, void const* rdlReader, CHAT_ID to, int unknown1);

	// Docking.cpp

	/**
	 * @brief Called when a player docks at a base.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void __stdcall BaseEnter(uint baseId, ClientId client);

	/**
	 * @brief Called when a player leaves a base.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void __stdcall BaseExit(uint baseId, ClientId client);

	/**
	 * @brief Called when the ship of a player appears in space.
	 * @param shipId The ship.
	 * @param client The player.
	 */
	void __stdcall PlayerLaunch(uint shipId, ClientId client);

	/**
	 * @brief Called when the ship of a player has finished the launch from a base.
	 * @param baseId The base.
	 * @param shipId The ship.
	 */
	void __stdcall LaunchComplete(uint baseId, uint shipId);

	// Trade.cpp

	/**
	 * @brief Called when a player picks up something in space.
	 * @param client The player.
	 * @param objects What it is.
	 */
	void __stdcall TractorObjects(ClientId client, XTractorObjects const& objects);

	/**
	 * @brief Called when a player drops cargo.
	 * @param client The player.
	 * @param cargo The cargo.
	 */
	void __stdcall JettisonCargo(ClientId client, XJettisonCargo const& cargo);

	/**
	 * @brief Called when the equipment of a player changes, for example because they have bought a ship.
	 * @param equipment All of the equipment.
	 * @param client The player.
	 */
	void __stdcall ReqEquipment(EquipDescList const& equipment, ClientId client);

	/**
	 * @brief Called when a player buys something.
	 * @param purchase What is bought, and how many.
	 * @param client The player.
	 */
	void __stdcall GFGoodBuy(SGFGoodBuyInfo const& purchase, ClientId client);

	/**
	 * @brief Called when a player sells something.
	 * @param sellInfo What is sold, and how many.
	 * @param client The player.
	 */
	void __stdcall GFGoodSell(SGFGoodSellInfo const& sellInfo, ClientId client);

	/**
	 * @brief Called when two players start to trade.
	 * @param client1 The first player.
	 * @param client2 The second player.
	 */
	void __stdcall InitiateTrade(ClientId client1, ClientId client2);

	/**
	 * @brief Called when two players finish their trade.
	 * @param client One of the players.
	 * @param accepted 1 if they have accepted it, and 0 if the trade was cancelled.
	 */
	void __stdcall TerminateTrade(ClientId client, int accepted);

	// Flight.cpp

	/**
	 * @brief Called when a player tells the server where their ship is.
	 * @param updateInfo The position and the speed.
	 * @param client The player.
	 */
	void __stdcall SPObjUpdate(SSPObjUpdateInfo const& updateInfo, ClientId client);

	/**
	 * @brief Called when a player switches a piece of equipment on or off.
	 * @param client The player.
	 * @param equip The equipment, and whether it is switched on.
	 */
	void __stdcall ActivateEquip(ClientId client, XActivateEquip const& equip);

	/**
	 * @brief Called when a player switches cruise on or off.
	 * @param client The player.
	 * @param cruise Whether it is switched on.
	 */
	void __stdcall ActivateCruise(ClientId client, XActivateCruise const& cruise);

	/**
	 * @brief Called when a player switches the thruster on or off.
	 * @param client The player.
	 * @param thrusters Whether it is switched on.
	 */
	void __stdcall ActivateThrusters(ClientId client, XActivateThrusters const& thrusters);

	/**
	 * @brief Called when a player enters a trade lane.
	 * @param client The player.
	 * @param tradelane The trade lane.
	 */
	void __stdcall GoTradelane(ClientId client, XGoTradelane const& tradelane);

	/**
	 * @brief Called when a player leaves a trade lane.
	 * @param client The player.
	 * @param shipId The ship.
	 * @param tradelaneRing1 One of the rings.
	 * @param tradelaneRing2 The other ring.
	 */
	void __stdcall StopTradelane(ClientId client, uint shipId, uint tradelaneRing1, uint tradelaneRing2);

	/**
	 * @brief Called when a player leaves a system.
	 * @param shipId The ship.
	 * @param client The player.
	 */
	void __stdcall SystemSwitchOutComplete(uint shipId, ClientId client);

	/**
	 * @brief Called when a player arrives in a system.
	 * @param systemId The system.
	 * @param shipId The ship.
	 */
	void __stdcall JumpInComplete(uint systemId, uint shipId);

	/**
	 * @brief Called when a player fires a weapon.
	 * @param client The player.
	 * @param weaponInfo The weapons, and where they are aimed at.
	 */
	void __stdcall FireWeapon(ClientId client, XFireWeaponInfo const& weaponInfo);

	/**
	 * @brief Called when a shot of a player hits something.
	 * @param collisionInfo What was hit, and with which ammo.
	 * @param client The player.
	 */
	void __stdcall SPMunitionCollision(SSPMunitionCollisionInfo const& collisionInfo, ClientId client);

	/**
	 * @brief Called when a player collides with something.
	 * @param collisionInfo What has collided, and the damage.
	 * @param client The player.
	 */
	void __stdcall SPObjCollision(SSPObjCollisionInfo const& collisionInfo, ClientId client);
} // namespace IServerImplHook
