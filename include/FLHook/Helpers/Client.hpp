#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <variant>
#include <vector>

enum EngineState
{
	ES_CRUISE,
	ES_THRUSTER,
	ES_ENGINE,
	ES_KILLED,
	ES_TRADELANE
};

enum EquipmentType
{
	ET_GUN,
	ET_TORPEDO,
	ET_CD,
	ET_MISSILE,
	ET_MINE,
	ET_CM,
	ET_SHIELDGEN,
	ET_THRUSTER,
	ET_SHIELDBAT,
	ET_NANOBOT,
	ET_MUNITION,
	ET_ENGINE,
	ET_OTHER,
	ET_SCANNER,
	ET_TRACTOR,
	ET_LIGHT
};

namespace Hk::Client
{
	/**
	 * Gets the current client id of the account.
	 * @param acc CAccount
	 * @returns On success : Client id of the active user of the account.
	 * @returns On fail : [PlayerNotLoggedIn] The function could not find a client id associated with the account id.
	 */
	DLL cpp::result<const uint, Error> GetClientIdFromAccount(const CAccount* acc);

	DLL std::wstring GetAccountIdByClientID(ClientId client);

	DLL CAccount* GetAccountByClientID(ClientId client);

	/**
	 * Gets the current client id of the character.
	 * @param character Wide string of the character name
	 * @returns On success : current client Id associated with that character name
	 * @returns On fail : [CharacterDoesNotExist] The function could not find a client id associated with this character name.
	 */
	DLL cpp::result<const uint, Error> GetClientIdFromCharName(const std::wstring& character);

	/**
	 * Checks to see if the client Id is valid
	 * @param client Client Id
	 * @returns If Valid: true
	 * @returns If Not Valid: false
	 */
	DLL bool IsValidClientID(ClientId client);

	/**
	 * Gets the account of the character
	 * @param character Wide string of the character name
	 * @returns On success : the account Id for that character
	 * @returns On fail : [CharacterDoesNotExist] The function could not find the account id associated with this character name.
	 */
	DLL cpp::result<CAccount*, Error> GetAccountByCharName(const std::wstring& character);

	/**
	 * Gets the account id in a wide string
	 * @param acc The account
	 * @returns On success : wide string of account Id
	 * @returns On fail : [CannotGetAccount] The function could not find the account.
	 */
	DLL cpp::result<const std::wstring, Error> GetAccountID(CAccount* acc);

	/**
	 * Gets the account id in a wide string
	 * @param fileName The account
	 * @returns On success : wide string of account Id
	 * @returns On fail : [CannotGetAccount] The function could not find the account.
	 */
	DLL bool IsEncoded(const std::string& fileName);

	DLL bool IsInCharSelectMenu(const uint& player);

	DLL cpp::result<const std::wstring, Error> GetCharacterNameByID(ClientId& client);
	DLL cpp::result<const uint, Error> ResolveID(const std::wstring& player);
	DLL cpp::result<ClientId, Error> ResolveShortCut(const std::wstring& wscShortcut);
	DLL cpp::result<ClientId, Error> GetClientIdByShip(ShipId ship);
	DLL std::wstring GetAccountDirName(const CAccount* acc);
	//! The path of the folder with the files of the account. It ends with a backslash.
	DLL std::string GetAccountFolder(const CAccount* acc);
	//! The file with what the players of an account have set with commands
	DLL std::string GetSettingsFile(const CAccount* acc);
	DLL cpp::result<const std::wstring, Error> GetCharFileName(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const std::wstring, Error> GetCharFileName(const std::variant<uint, std::wstring>& player, bool returnValueIfNoFile);
	DLL std::string GetCharFilePath(const CAccount* acc, const std::wstring& character);
	DLL cpp::result<const std::wstring, Error> GetBaseNickByID(uint baseId);
	DLL cpp::result<const std::wstring, Error> GetPlayerSystem(ClientId client);
	DLL cpp::result<const std::wstring, Error> GetSystemNickByID(uint systemId);
	//! Everyone who is connected, also those who have not chosen a character yet
	DLL std::vector<uint> GetClients();
	DLL std::vector<uint> GetClientsInSystem(SystemId system);
	DLL cpp::result<void, Error> LockAccountAccess(CAccount* acc, bool bKick);
	DLL cpp::result<void, Error> UnlockAccountAccess(CAccount* acc);
	DLL cpp::result<void, Error> PlaySoundEffect(ClientId client, uint soundId);
	DLL void GetItemsForSale(uint baseId, std::list<uint>& lstItems);
	DLL cpp::result<IObjInspectImpl*, Error> GetInspect(ClientId client);
	DLL EngineState GetEngineState(ClientId client);
	DLL EquipmentType GetEqType(Archetype::Equipment* eq);
} // namespace Hk::Client
