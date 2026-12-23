#pragma once
#include "Global.hpp"
#include "Diagnostics/PerformanceTimer.hpp"

/* The game calls the functions in the folders Client and Server instead of its own ones: those of IClientImpl to send something to a client, and those of
 * IServerImpl when something comes from a client. The folder Engine has the hooks for what the game does inside of itself.
 *
 * Most of them only write the call to the debug log, call the plugins, the function of the game, and then the plugins again. They are listed in
 * ClientInterface.cpp and ServerInterface.cpp. Where FLHook itself has something to do, the function is in the file of its topic. */

// The value of an argument for the debug log. Structs and lists are not written out.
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
		return value ? wstos(value) : "";
	else if constexpr (std::is_pointer_v<T>)
		return std::format("{}", static_cast<const void*>(value));
	else
		return "...";
}

// Use LOG_CALL(client, shipId) to log "FunctionName(client = 1, shipId = 2)".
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

#define LOG_CALL(...) LogCall(__FUNCTION__, #__VA_ARGS__, __VA_ARGS__)

// Calls a function of the server, and logs if it takes long. An exception is logged as well, and then the first argument is executed.
#define CALL_SERVER_OR(onException, ...)                                                                         \
	{                                                                                                            \
		static PerformanceTimer timer(__FUNCTION__, 100);                                                        \
		timer.start();                                                                                           \
		TRY_HOOK                                                                                                 \
		{                                                                                                        \
			__VA_ARGS__;                                                                                         \
		}                                                                                                        \
		CATCH_HOOK({                                                                                             \
			AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in {} on server call", __FUNCTION__)); \
			onException;                                                                                         \
		})                                                                                                       \
		timer.stop();                                                                                            \
	}

#define CALL_SERVER(...) CALL_SERVER_OR((void)0, __VA_ARGS__)

#define CHECK_FOR_DISCONNECT                                                                                                   \
	if (ClientInfo[client].bDisconnected)                                                                                      \
	{                                                                                                                          \
		AddLog(LogType::Normal, LogLevel::Err, std::format("Ignoring disconnected client in {} id={}", __FUNCTION__, client)); \
		return;                                                                                                                \
	}

namespace IServerImplHook
{
	struct ServerFunction
	{
		FARPROC function;
		long offset; // in the table of functions of the object Server
	};
	extern const std::vector<ServerFunction> functions;

	// Server.cpp
	bool __stdcall Startup(SStartupInfo const& si);
	int __stdcall Update();
	void __stdcall Shutdown();

	// Connection.cpp
	void __stdcall OnConnect(ClientId client);
	void __stdcall Login(SLoginInfo const& li, ClientId client);
	void __stdcall DisConnect(ClientId client, EFLConnection conn);

	// Character.cpp
	void __stdcall CharacterInfoReq(ClientId client, bool _genArg1);
	void __stdcall CharacterSelect(CHARACTER_ID const& cid, ClientId client);

	// Chat.cpp
	void __stdcall SubmitChat(CHAT_ID cidFrom, ulong size, void const* rdlReader, CHAT_ID cidTo, int _genArg1);

	// Docking.cpp
	void __stdcall BaseEnter(uint baseId, ClientId client);
	void __stdcall BaseExit(uint baseId, ClientId client);
	void __stdcall PlayerLaunch(uint shipId, ClientId client);
	void __stdcall LaunchComplete(uint baseId, uint shipId);

	// Trade.cpp
	void __stdcall GFGoodSell(SGFGoodSellInfo const& _genArg1, ClientId client);
	void __stdcall InitiateTrade(ClientId client1, ClientId client2);
	void __stdcall TerminateTrade(ClientId client, int accepted);

	// Flight.cpp
	void __stdcall SPObjUpdate(SSPObjUpdateInfo const& ui, ClientId client);
	void __stdcall ActivateEquip(ClientId client, XActivateEquip const& aq);
	void __stdcall ActivateCruise(ClientId client, XActivateCruise const& ac);
	void __stdcall ActivateThrusters(ClientId client, XActivateThrusters const& at);
	void __stdcall GoTradelane(ClientId client, XGoTradelane const& gt);
	void __stdcall StopTradelane(ClientId client, uint shipId, uint tradelaneRing1, uint tradelaneRing2);
	void __stdcall SystemSwitchOutComplete(uint shipId, ClientId client);
	void __stdcall JumpInComplete(uint systemId, uint shipId);
	void __stdcall FireWeapon(ClientId client, XFireWeaponInfo const& fwi);
	void __stdcall SPMunitionCollision(SSPMunitionCollisionInfo const& mci, ClientId client);
	void __stdcall SPObjCollision(SSPObjCollisionInfo const& oci, ClientId client);
} // namespace IServerImplHook
