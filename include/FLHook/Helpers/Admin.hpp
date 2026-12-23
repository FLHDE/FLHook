#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <variant>

// taken from directplay
struct _DPN_CONNECTION_INFO
{
	DWORD dwSize;
	DWORD dwRoundTripLatencyMS;
	DWORD dwThroughputBPS;
	DWORD dwPeakThroughputBPS;
	DWORD dwBytesSentGuaranteed;
	DWORD dwPacketsSentGuaranteed;
	DWORD dwBytesSentNonGuaranteed;
	DWORD dwPacketsSentNonGuaranteed;
	DWORD dwBytesRetried;
	DWORD dwPacketsRetried;
	DWORD dwBytesDropped;
	DWORD dwPacketsDropped;
	DWORD dwMessagesTransmittedHighPriority;
	DWORD dwMessagesTimedOutHighPriority;
	DWORD dwMessagesTransmittedNormalPriority;
	DWORD dwMessagesTimedOutNormalPriority;
	DWORD dwMessagesTransmittedLowPriority;
	DWORD dwMessagesTimedOutLowPriority;
	DWORD dwBytesReceivedGuaranteed;
	DWORD dwPacketsReceivedGuaranteed;
	DWORD dwBytesReceivedNonGuaranteed;
	DWORD dwPacketsReceivedNonGuaranteed;
	DWORD dwMessagesReceived;
};
using DPN_CONNECTION_INFO = _DPN_CONNECTION_INFO;

struct PlayerInfo
{
	uint client = 0;
	std::wstring character;
	std::wstring wscBase;
	std::wstring wscSystem;
	uint iSystem = 0;
	uint ship = 0;
	DPN_CONNECTION_INFO connectionInfo {};
	std::wstring wscIP;
	std::wstring wscHostname;
};

struct BaseHealth
{
	float currentHealth;
	float maxHealth;
};

namespace Hk::Admin
{
	DLL std::wstring GetPlayerIP(ClientId client);
	DLL cpp::result<PlayerInfo, Error> GetPlayerInfo(const std::variant<uint, std::wstring>& player, bool bAlsoCharmenu);
	DLL std::list<PlayerInfo> GetPlayers();
	DLL cpp::result<DPN_CONNECTION_INFO, Error> GetConnectionStats(ClientId client);
	DLL cpp::result<void, Error> SetAdmin(const std::variant<uint, std::wstring>& player, const std::wstring& wscRights);
	DLL cpp::result<std::wstring, Error> GetAdmin(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> DelAdmin(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> ChangeNPCSpawn(bool bDisable);
	DLL cpp::result<BaseHealth, Error> GetBaseStatus(const std::wstring& wscBasename);
	DLL Fuse* GetFuseFromID(uint iFuseId);
	DLL bool LightFuse(IObjRW* ship, uint iFuseId, float fDelay, float fLifetime, float fSkip);
	DLL bool UnLightFuse(IObjRW* ship, uint iFuseId);
	DLL CEqObj* GetEqObjFromObjRW(struct IObjRW* objRW);
} // namespace Hk::Admin
