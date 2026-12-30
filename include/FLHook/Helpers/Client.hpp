#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <variant>
#include <vector>

/** @brief What the engine of a ship does. */
enum class EngineState
{
	Cruise,
	Thruster,
	Engine,
	Killed,
	Tradelane
};

/** @brief What kind of equipment something is. */
enum class EquipmentType
{
	Gun,
	Torpedo,
	CruiseDisruptor,
	Missile,
	Mine,
	Countermeasure,
	ShieldGenerator,
	Thruster,
	ShieldBattery,
	Nanobot,
	Munition,
	Engine,
	Other,
	Scanner,
	Tractor,
	Light
};

namespace Hk::Client
{
	/**
	 * @brief Finds the player who is logged in to an account.
	 * @param account The account.
	 * @return The client ID. The error is PlayerNotLoggedIn if there is none.
	 */
	DLL cpp::result<const uint, Error> GetClientIdFromAccount(const CAccount* account);

	/**
	 * @brief Finds the account of a player.
	 * @param client The player.
	 * @return The ID of the account.
	 */
	DLL std::wstring GetAccountIdByClientID(ClientId client);

	/**
	 * @brief Finds the account of a player.
	 * @param client The player.
	 * @return The account.
	 */
	DLL CAccount* GetAccountByClientID(ClientId client);

	/**
	 * @brief Finds the player who is playing a character.
	 * @param character The name of the character.
	 * @return The client ID, or an error.
	 */
	DLL cpp::result<const uint, Error> GetClientIdFromCharName(const std::wstring& character);

	/**
	 * @brief Checks whether there is a player with this ID.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	DLL bool IsValidClientID(ClientId client);

	/**
	 * @brief Finds the account of a character, who does not have to be online.
	 * @param character The name of the character.
	 * @return The account. The error is CharacterDoesNotExist if there is no such character.
	 */
	DLL cpp::result<CAccount*, Error> GetAccountByCharName(const std::wstring& character);

	/**
	 * @brief Finds the ID of an account.
	 * @param account The account.
	 * @return The ID, or an error.
	 */
	DLL cpp::result<const std::wstring, Error> GetAccountID(CAccount* account);

	/**
	 * @brief Checks whether the file of a character is encrypted.
	 * @param fileName The name of the file.
	 * @return True if that is the case.
	 */
	DLL bool IsEncoded(const std::string& fileName);

	/**
	 * @brief Checks whether a player has not chosen a character yet.
	 * @param player The player.
	 * @return True if that is the case.
	 */
	DLL bool IsInCharSelectMenu(const uint& player);

	/**
	 * @brief Finds the character of a player.
	 * @param client The player.
	 * @return The name. The error is CharacterNotSelected if the player has not chosen one yet.
	 */
	DLL cpp::result<const std::wstring, Error> GetCharacterNameByID(ClientId& client);

	/**
	 * @brief Finds the player for a text like "id 5".
	 * @param player The text.
	 * @return The client ID, or an error.
	 */
	DLL cpp::result<const uint, Error> ResolveID(const std::wstring& player);

	/**
	 * @brief Finds the player for a text like "sc Bob", if there is only one whose name contains this.
	 * @param shortcut The text.
	 * @return The client ID, or an error.
	 */
	DLL cpp::result<ClientId, Error> ResolveShortCut(const std::wstring& shortcut);

	/**
	 * @brief Finds the player who is flying a ship.
	 * @param ship The ship.
	 * @return The player. The error is InvalidShip if it belongs to nobody.
	 */
	DLL cpp::result<ClientId, Error> GetClientIdByShip(ShipId ship);

	/**
	 * @brief Finds the folder of an account.
	 * @param account The account.
	 * @return The name of the folder.
	 */
	DLL std::wstring GetAccountDirName(const CAccount* account);

	/**
	 * @brief Finds the folder with the files of an account.
	 * @param account The account.
	 * @return The path, which ends with a backslash.
	 */
	DLL std::string GetAccountFolder(const CAccount* account);

	/**
	 * @brief Finds the file with what the players of an account have set with commands.
	 * @param account The account.
	 * @return The path.
	 */
	DLL std::string GetSettingsFile(const CAccount* account);

	/**
	 * @brief Finds the file of a character.
	 * @param player The player, as client ID or name of the character.
	 * @return The name of the file without ".fl", or an error.
	 */
	DLL cpp::result<const std::wstring, Error> GetCharFileName(const PlayerRef& player);

	/**
	 * @brief Finds how the file of a character is called, whether it exists or not.
	 * @param character The name of the character.
	 * @return The name of the file without ".fl".
	 */
	DLL std::wstring GetFileNameByCharName(const std::wstring& character);

	/**
	 * @brief Finds the file of a character, whether it exists or not.
	 * @param account The account.
	 * @param character The name of the character.
	 * @return The path.
	 */
	DLL std::string GetCharFilePath(const CAccount* account, const std::wstring& character);

	/**
	 * @brief Finds the nickname of a base.
	 * @param baseId The base.
	 * @return The nickname, or an error.
	 */
	DLL cpp::result<const std::wstring, Error> GetBaseNickByID(uint baseId);

	/**
	 * @brief Finds in which system a player is.
	 * @param client The player.
	 * @return The nickname of the system, or an error.
	 */
	DLL cpp::result<const std::wstring, Error> GetPlayerSystem(ClientId client);

	/**
	 * @brief Finds the nickname of a system.
	 * @param systemId The system.
	 * @return The nickname, or an error.
	 */
	DLL cpp::result<const std::wstring, Error> GetSystemNickByID(uint systemId);

	/**
	 * @brief Finds everyone who is connected, also those who have not chosen a character yet.
	 * @return The players.
	 */
	DLL std::vector<uint> GetClients();

	/**
	 * @brief Finds everyone who is in a system.
	 * @param system The system.
	 * @return The players.
	 */
	DLL std::vector<uint> GetClientsInSystem(SystemId system);

	/**
	 * @brief Stops anyone from logging in to an account.
	 * @param account The account.
	 * @param kick Whether a player who is logged in is kicked.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> LockAccountAccess(CAccount* account, bool kick);

	/**
	 * @brief Allows to log in to an account again.
	 * @param account The account.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> UnlockAccountAccess(CAccount* account);

	/**
	 * @brief Kicks whoever is logged in to an account, also if they have not chosen a character yet.
	 * @param account The account.
	 */
	DLL void KickFromAccount(CAccount* account);

	/**
	 * @brief Plays a sound for a player.
	 * @param client The player.
	 * @param soundId The ID of the sound.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> PlaySoundEffect(ClientId client, uint soundId);

	/**
	 * @brief Finds what a base sells, with ships and equipment.
	 * @param baseId The base.
	 * @param items Receives the IDs of the goods.
	 */
	DLL void GetItemsForSale(uint baseId, std::list<uint>& items);

	/**
	 * @brief Finds the ship of a player as an object of the game, which knows more than the functions in pub.
	 * @param client The player.
	 * @return The ship, or an error.
	 */
	DLL cpp::result<IObjInspectImpl*, Error> GetInspect(ClientId client);

	/**
	 * @brief Finds what the engine of a player is doing.
	 * @param client The player.
	 * @return Whether it is a trade lane, cruise, the thruster, the engine, or nothing.
	 */
	DLL EngineState GetEngineState(ClientId client);

	/**
	 * @brief Finds what kind of equipment an item is.
	 * @param equipment The item.
	 * @return The kind.
	 */
	DLL EquipmentType GetEqType(Archetype::Equipment* equipment);
} // namespace Hk::Client
