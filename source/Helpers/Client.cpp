#include "Global.hpp"
#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Helpers.hpp"

namespace Hk::Client
{
	cpp::result<const uint, Error> GetClientIdFromAccount(const CAccount* account)
	{
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			if (playerData->Account == account)
			{
				return playerData->iOnlineId;
			}
		}

		return cpp::fail(Error::PlayerNotLoggedIn);
	}

	cpp::result<const uint, Error> GetClientIdFromCharName(const std::wstring& character)
	{
		const auto account = GetAccountByCharName(character);
		if (account.has_error())
			return cpp::fail(account.error());

		const auto client = GetClientIdFromAccount(account.value());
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

		uint baseId = 0;
		uint systemId = 0;
		pub::Player::GetBase(client, baseId);
		pub::Player::GetSystem(client, systemId);
		return !baseId && !systemId;
	}

	bool IsValidClientID(ClientId client)
	{
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			if (playerData->iOnlineId == client)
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
			uint id = 0;
			swscanf_s(characterLower.c_str(), L"id %u", &id);
			if (!IsValidClientID(id))
				return cpp::fail(Error::InvalidClientId);

			return id;
		}

		return cpp::fail(Error::InvalidIdString);
	}

	cpp::result<ClientId, Error> ResolveShortCut(const std::wstring& shortcut)
	{
		std::wstring lowerShortcut = ToLower(shortcut);
		if (!lowerShortcut.starts_with(L"sc "))
			return cpp::fail(Error::InvalidShortcutString);

		lowerShortcut = lowerShortcut.substr(3);

		uint clientFound = UINT_MAX;
		for (auto client : GetClients())
		{
			const auto characterName = GetCharacterNameByID(client);
			if (characterName.has_error())
				continue;

			if (ToLower(characterName.value()).find(lowerShortcut) != -1)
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
		// 0 is no ship. All players who are not in space have it.
		if (const auto foundClient = std::ranges::find(ClientInfo, ship, &ClientData::ship); ship && foundClient != ClientInfo.end())
			return std::ranges::distance(ClientInfo.begin(), foundClient);

		return cpp::fail(Error::InvalidShip);
	}

	cpp::result<const std::wstring, Error> GetBaseNickByID(uint baseId)
	{
		char nickname[1024] = "";
		pub::GetBaseNickname(nickname, sizeof(nickname), baseId);
		if (!*nickname)
			return cpp::fail(Error::InvalidBase);

		return ToWide(nickname);
	}

	cpp::result<const std::wstring, Error> GetSystemNickByID(uint systemId)
	{
		char nickname[1024] = "";
		pub::GetSystemNickname(nickname, sizeof(nickname), systemId);
		if (!*nickname)
			return cpp::fail(Error::InvalidSystem);

		return ToWide(nickname);
	}

	cpp::result<const std::wstring, Error> GetPlayerSystem(ClientId client)
	{
		if (!IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);
		return GetSystemNickByID(systemId);
	}

	void GetItemsForSale(uint baseId, std::list<uint>& items)
	{
		items.clear();

		std::array<int, 1024> goodIds {};
		int size = 256;
		{
			// Meanwhile, the server does not leave out what isn't a commodity
			PatchList everything;
			everything.Write(SRV_ADDR(0x32EC2), {0x90, 0x90});
			pub::Market::GetCommoditiesForSale(baseId, reinterpret_cast<uint* const>(goodIds.data()), &size);
		}

		for (int i = 0; (i < size); i++)
			items.push_back(goodIds[i]);
	}

	cpp::result<IObjInspectImpl*, Error> GetInspect(ClientId client)
	{
		uint ship = 0;
		pub::Player::GetShip(client, ship);
		uint unknown = 0;
		IObjInspectImpl* inspect = nullptr;
		if (!GetShipInspect(ship, inspect, unknown))
			return cpp::fail(Error::InvalidShip);
		else
			return inspect;
	}

	EngineState GetEngineState(ClientId client)
	{
		if (ClientInfo[client].isInTradelane)
			return EngineState::Tradelane;
		else if (ClientInfo[client].isCruiseActive)
			return EngineState::Cruise;
		else if (ClientInfo[client].isThrusterActive)
			return EngineState::Thruster;
		else if (!ClientInfo[client].isEngineKilled)
			return EngineState::Engine;
		else
			return EngineState::Killed;
	}

	/**
	 * @brief Finds what kind of gun this is.
	 * @param gun The gun.
	 * @return A gun, a missile, a torpedo or a cruise disruptor.
	 */
	static EquipmentType GetGunType(const Archetype::Gun* gun)
	{
		const uint hardpointType = gun->get_hp_type_by_index(0);
		if (hardpointType == 36)
			return EquipmentType::Torpedo;
		if (hardpointType == 35)
			return EquipmentType::CruiseDisruptor;

		int isMissile = 0;
		memcpy(&isMissile, reinterpret_cast<const char*>(Archetype::GetEquipment(gun->iProjectileArchId)) + 0x90, 4);
		return isMissile ? EquipmentType::Missile : EquipmentType::Gun;
	}

	EquipmentType GetEqType(Archetype::Equipment* equipment)
	{
		// Each type is a class of its own in common.dll, so it can be told by the address of the table with its functions
		switch (*reinterpret_cast<char**>(equipment) - ModuleAddress(commonDll, 0))
		{
			case 0x139C38:
				return GetGunType(static_cast<const Archetype::Gun*>(equipment));
			case 0x139C90:
				return EquipmentType::Countermeasure;
			case 0x139BB4:
				return EquipmentType::ShieldGenerator;
			case 0x139BE0:
				return EquipmentType::Thruster;
			case 0x1399FC:
				return EquipmentType::ShieldBattery;
			case 0x1399D0:
				return EquipmentType::Nanobot;
			case 0x139CE8:
				return EquipmentType::Munition;
			case 0x139C64:
				return EquipmentType::Mine;
			case 0x139AAC:
				return EquipmentType::Engine;
			case 0x13994C:
				return EquipmentType::Light;
			case 0x139920:
				return EquipmentType::Scanner;
			case 0x139978:
				return EquipmentType::Tractor;
			default:
				return EquipmentType::Other;
		}
	}

	uint ExtractClientID(const std::variant<uint, std::wstring>& player)
	{
		if (!player.index())
		{
			const uint id = std::get<uint>(player);
			return IsValidClientID(id) ? id : -1;
		}

		const std::wstring characterName = std::get<std::wstring>(player);

		// The name can also be "id 5"
		if (characterName.rfind(L"id ", 0) != std::wstring::npos)
		{
			const auto id = ResolveID(characterName);
			if (id.has_error())
			{
				return UINT_MAX;
			}

			return id.value();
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
			if (player->iOnlineId >= 1 && player->iOnlineId <= MAX_CLIENT_ID)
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
