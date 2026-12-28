#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <variant>

/** @brief What DirectPlay knows about a connection. */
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

/** @brief What admins can see about a player. */
struct PlayerInfo
{
	uint client = 0;
	std::wstring character;
	std::wstring base;
	std::wstring system;
	uint systemId = 0;
	uint ship = 0;
	DPN_CONNECTION_INFO connectionInfo {};
	std::wstring ip;
	std::wstring hostName;
};

/** @brief How damaged a base is. */
struct BaseHealth
{
	float currentHealth;
	float maxHealth;
};

namespace Hk::Admin
{
	/**
	 * @brief Finds the IP address of a player.
	 * @param client The player.
	 * @return The address, or an empty text if it is not known.
	 */
	DLL std::wstring GetPlayerIP(ClientId client);

	/**
	 * @brief Finds who a player is, and where.
	 * @param player The player, as client ID or name of the character.
	 * @param alsoInCharacterMenu Whether players count who have not chosen a character yet.
	 * @return The player, or an error.
	 */
	DLL cpp::result<PlayerInfo, Error> GetPlayerInfo(const std::variant<uint, std::wstring>& player, bool alsoInCharacterMenu);

	/**
	 * @brief Finds everyone who is playing.
	 * @return The players, without those who have not chosen a character yet.
	 */
	DLL std::list<PlayerInfo> GetPlayers();

	/**
	 * @brief Finds how good the connection of a player is.
	 * @param client The player.
	 * @return The numbers from DirectPlay, or an error.
	 */
	DLL cpp::result<DPN_CONNECTION_INFO, Error> GetConnectionStats(ClientId client);

	/**
	 * @brief Makes a player an admin.
	 * @param player The player, as client ID or name of the character.
	 * @param rights The names of the rights, e.g. "cash, kickban".
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetAdmin(const std::variant<uint, std::wstring>& player, const std::wstring& rights);

	/**
	 * @brief Finds what a player may do as an admin.
	 * @param player The player, as client ID or name of the character.
	 * @return The names of the rights. The error is NoAdmin for other players.
	 */
	DLL cpp::result<std::wstring, Error> GetAdmin(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Takes all rights of an admin away.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> DelAdmin(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Stops or allows new NPCs.
	 * @param disable Whether they are stopped.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> ChangeNPCSpawn(bool disable);

	/**
	 * @brief Finds in which state a base is.
	 * @param baseName The nickname of the base.
	 * @return Its health, or an error.
	 */
	DLL cpp::result<BaseHealth, Error> GetBaseStatus(const std::wstring& baseName);

	/**
	 * @brief Finds a fuse, which is an effect that can burn on a ship.
	 * @param fuseId The ID of the fuse.
	 * @return The fuse.
	 */
	DLL Fuse* GetFuseFromID(uint fuseId);

	/**
	 * @brief Lights a fuse on a ship.
	 * @param ship The ship.
	 * @param fuseId The ID of the fuse.
	 * @param delay The seconds until it starts.
	 * @param lifetime For how many seconds it burns. With 0, it uses its own time.
	 * @param skip How much of it is skipped.
	 * @return True if it was lit.
	 */
	DLL bool LightFuse(IObjRW* ship, uint fuseId, float delay, float lifetime, float skip);

	/**
	 * @brief Puts out a fuse on a ship.
	 * @param ship The ship.
	 * @param fuseId The ID of the fuse.
	 * @return True if it was burning.
	 */
	DLL bool UnLightFuse(IObjRW* ship, uint fuseId);

	/**
	 * @brief Finds the object of the engine for a ship or a solar.
	 * @param object The ship or the solar.
	 * @return The object.
	 */
	DLL CEqObj* GetEqObjFromObjRW(struct IObjRW* object);
} // namespace Hk::Admin
