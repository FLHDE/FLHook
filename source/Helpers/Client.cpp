#include "Global.hpp"
#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Helpers.hpp"

namespace Hk::Client
{
	cpp::result<const uint, Error> GetClientIdFromAccount(const CAccount* acc)
	{
		PlayerData* playerDb = nullptr;
		while ((playerDb = Players.traverse_active(playerDb)))
		{
			if (playerDb->Account == acc)
			{
				return playerDb->iOnlineId;
			}
		}

		return cpp::fail(Error::PlayerNotLoggedIn);
	}

	cpp::result<const uint, Error> GetClientIdFromCharName(const std::wstring& character)
	{
		const auto acc = GetAccountByCharName(character);
		if (acc.has_error())
			return cpp::fail(acc.error());

		const auto client = GetClientIdFromAccount(acc.value());
		if (client.has_error())
			return cpp::fail(client.error());

		const auto newCharacter = GetCharacterNameByID(client.value());
		if (newCharacter.has_error())
			return cpp::fail(newCharacter.error());

		if (ToLower(newCharacter.value()).compare(ToLower(character)) != 0)
			return cpp::fail(Error::CharacterDoesNotExist);

		return client;
	}

	bool IsInCharSelectMenu(const uint& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		if (client == UINT_MAX)
			return false;

		uint iBase = 0;
		uint iSystem = 0;
		pub::Player::GetBase(client, iBase);
		pub::Player::GetSystem(client, iSystem);
		return !iBase && !iSystem;
	}

	bool IsValidClientID(ClientId client)
	{
		PlayerData* playerDb = nullptr;
		while ((playerDb = Players.traverse_active(playerDb)))
		{
			if (playerDb->iOnlineId == client)
				return true;
		}

		return false;
	}

	cpp::result<const std::wstring, Error> GetCharacterNameByID(ClientId& client)
	{
		if (!IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		const auto* name = ToWChar(Players.GetActiveCharacterName(client));
		if (!name)
			return cpp::fail(Error::CharacterNotSelected);

		return name;
	}

	cpp::result<const uint, Error> ResolveID(const std::wstring& character)
	{
		if (const std::wstring characterLower = ToLower(character); characterLower.starts_with(L"id "))
		{
			uint iId = 0;
			swscanf_s(characterLower.c_str(), L"id %u", &iId);
			if (!IsValidClientID(iId))
				return cpp::fail(Error::InvalidClientId);

			return iId;
		}

		return cpp::fail(Error::InvalidIdString);
	}

	cpp::result<ClientId, Error> ResolveShortCut(const std::wstring& wscShortcut)
	{
		std::wstring wscShortcutLower = ToLower(wscShortcut);
		if (!wscShortcutLower.starts_with(L"sc "))
			return cpp::fail(Error::InvalidShortcutString);

		wscShortcutLower = wscShortcutLower.substr(3);

		uint clientFound = UINT_MAX;
		for (auto client : GetClients())
		{
			const auto characterName = GetCharacterNameByID(client);
			if (characterName.has_error())
				continue;

			if (ToLower(characterName.value()).find(wscShortcutLower) != -1)
			{
				if (clientFound == UINT_MAX)
					clientFound = client;
				else
					return cpp::fail(Error::AmbiguousShortcut);
			}
		}

		if (clientFound == UINT_MAX)
			return cpp::fail(Error::NoMatchingPlayer);

		return clientFound;
	}

	cpp::result<ClientId, Error> GetClientIdByShip(const ShipId ship)
	{
		if (auto foundClient = std::ranges::find_if(ClientInfo, [ship](const CLIENT_INFO& ci) { return ci.ship == ship; }); foundClient != ClientInfo.end())
			return std::ranges::distance(ClientInfo.begin(), foundClient);

		return cpp::fail(Error::InvalidShip);
	}

	cpp::result<const std::wstring, Error> GetBaseNickByID(uint baseId)
	{
		std::string base;
		base.resize(1024);
		pub::GetBaseNickname(base.data(), base.capacity(), baseId);
		base.resize(1024); // Without calling another core function will result in length not being updated

		if (base.empty())
			return cpp::fail(Error::InvalidBase);

		return stows(base);
	}

	cpp::result<const std::wstring, Error> GetSystemNickByID(uint systemId)
	{
		std::string system;
		system.resize(1024);
		pub::GetSystemNickname(system.data(), system.capacity(), systemId);
		system.resize(1024); // Without calling another core function will result in length not being updated

		if (system.empty())
			return cpp::fail(Error::InvalidSystem);

		return stows(system);
	}

	cpp::result<const std::wstring, Error> GetPlayerSystem(ClientId client)
	{
		if (!IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);
		return GetSystemNickByID(systemId);
	}

	void GetItemsForSale(uint baseId, std::list<uint>& lstItems)
	{
		lstItems.clear();

		std::array<int, 1024> arr {};
		int size = 256;
		{
			// Meanwhile, the server does not leave out what isn't a commodity
			PatchList everything;
			everything.Write(SRV_ADDR(0x32EC2), {0x90, 0x90});
			pub::Market::GetCommoditiesForSale(baseId, reinterpret_cast<uint* const>(arr.data()), &size);
		}

		for (int i = 0; (i < size); i++)
			lstItems.push_back(arr[i]);
	}

	cpp::result<IObjInspectImpl*, Error> GetInspect(ClientId client)
	{
		uint ship = 0;
		pub::Player::GetShip(client, ship);
		uint iDunno = 0;
		IObjInspectImpl* inspect = nullptr;
		if (!GetShipInspect(ship, inspect, iDunno))
			return cpp::fail(Error::InvalidShip);
		else
			return inspect;
	}

	EngineState GetEngineState(ClientId client)
	{
		if (ClientInfo[client].bTradelane)
			return ES_TRADELANE;
		else if (ClientInfo[client].bCruiseActivated)
			return ES_CRUISE;
		else if (ClientInfo[client].bThrusterActivated)
			return ES_THRUSTER;
		else if (!ClientInfo[client].bEngineKilled)
			return ES_ENGINE;
		else
			return ES_KILLED;
	}

	static EquipmentType GetGunType(const Archetype::Gun* gun)
	{
		const uint hardpointType = gun->get_hp_type_by_index(0);
		if (hardpointType == 36)
			return ET_TORPEDO;
		if (hardpointType == 35)
			return ET_CD;

		int isMissile = 0;
		memcpy(&isMissile, reinterpret_cast<const char*>(Archetype::GetEquipment(gun->iProjectileArchId)) + 0x90, 4);
		return isMissile ? ET_MISSILE : ET_GUN;
	}

	EquipmentType GetEqType(Archetype::Equipment* eq)
	{
		// Each type is a class of its own in common.dll, so it can be told by the address of the table with its functions
		switch (*reinterpret_cast<char**>(eq) - ModuleAddress(hModCommon, 0))
		{
			case 0x139C38:
				return GetGunType(static_cast<const Archetype::Gun*>(eq));
			case 0x139C90:
				return ET_CM;
			case 0x139BB4:
				return ET_SHIELDGEN;
			case 0x139BE0:
				return ET_THRUSTER;
			case 0x1399FC:
				return ET_SHIELDBAT;
			case 0x1399D0:
				return ET_NANOBOT;
			case 0x139CE8:
				return ET_MUNITION;
			case 0x139C64:
				return ET_MINE;
			case 0x139AAC:
				return ET_ENGINE;
			case 0x13994C:
				return ET_LIGHT;
			case 0x139920:
				return ET_SCANNER;
			case 0x139978:
				return ET_TRACTOR;
			default:
				return ET_OTHER;
		}
	}

	uint ExtractClientID(const std::variant<uint, std::wstring>& player)
	{
		// If index is 0, we just use the client Id we are given
		if (!player.index())
		{
			const uint id = std::get<uint>(player);
			return IsValidClientID(id) ? id : -1;
		}

		// Otherwise we have a character name
		const std::wstring characterName = std::get<std::wstring>(player);

		// Check if its an id string
		if (characterName.rfind(L"id ", 0) != std::wstring::npos)
		{
			const auto val = ResolveID(characterName);
			if (val.has_error())
			{
				return UINT_MAX;
			}

			return val.value();
		}

		const auto client = GetClientIdFromCharName(characterName);
		if (client.has_error())
		{
			return UINT_MAX;
		}

		return client.value();
	}

	cpp::result<void, Error> PlaySoundEffect(ClientId client, uint soundId)
	{
		if (Hk::Client::IsValidClientID(client))
		{
			pub::Audio::PlaySoundEffect(client, soundId);
			return {};
		}
		return cpp::fail(Error::PlayerNotLoggedIn);
	}

	std::vector<uint> GetClients()
	{
		std::vector<uint> clients;
		PlayerData* player = nullptr;
		while ((player = Players.traverse_active(player)))
		{
			// The server can give out higher IDs than it can handle
			if (player->iOnlineId >= 1 && player->iOnlineId <= MaxClientId)
				clients.push_back(player->iOnlineId);
		}
		return clients;
	}

	std::vector<uint> GetClientsInSystem(SystemId system)
	{
		auto clients = GetClients();
		std::erase_if(clients, [system](uint client) { return Players[client].systemId != system; });
		return clients;
	}
} // namespace Hk::Client
