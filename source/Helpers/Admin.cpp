#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Helpers.hpp"

namespace Hk::Admin
{
	/**
	 * @brief Finds a function of an interface of DirectPlay.
	 * @param interfacePointer The interface.
	 * @param number The place of the function in its table, starting with 0.
	 * @return The function.
	 */
	template<typename Function>
	static Function GetFunction(void* interfacePointer, int number)
	{
		return (*static_cast<Function**>(interfacePointer))[number];
	}

	/** @brief Finds the IP address of a player. */
	std::wstring GetPlayerIP(ClientId client)
	{
		const auto* connection = reinterpret_cast<const char*>(clientProxyArray[client - 1]);
		if (!connection)
			return L"";

		void* server = *reinterpret_cast<void**>(reinterpret_cast<char*>(directPlayServer) + 4);
		const DWORD player = *reinterpret_cast<const DWORD*>(connection + 8);

		using GetClientAddress = HRESULT(__stdcall*)(void*, DWORD, void**, DWORD);
		void* address = nullptr;
		if (FAILED(GetFunction<GetClientAddress>(server, 10)(server, player, &address, 0)))
			return L"";

		using GetComponentByName = HRESULT(__stdcall*)(void*, const wchar_t*, void*, DWORD*, DWORD*);
		std::array<wchar_t, 512> ip {};
		DWORD size = sizeof(ip);
		DWORD type = 0;
		GetFunction<GetComponentByName>(address, 16)(address, L"hostname", ip.data(), &size, &type);

		using Release = ULONG(__stdcall*)(void*);
		GetFunction<Release>(address, 2)(address);
		return ip.data();
	}

	/** @brief Finds who a player is, and where. */
	cpp::result<PlayerInfo, Error> GetPlayerInfo(const PlayerRef& player, bool alsoInCharacterMenu)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || (Hk::Client::IsInCharSelectMenu(client) && !alsoInCharacterMenu))
			return cpp::fail(Error::PlayerNotLoggedIn);

		PlayerInfo info;
		const wchar_t* characterName = ToWChar(Players.GetActiveCharacterName(client));

		info.client = client;
		info.character = characterName ? characterName : L"";

		uint baseId = 0;
		uint systemId = 0;
		pub::Player::GetBase(client, baseId);
		pub::Player::GetSystem(client, systemId);
		pub::Player::GetShip(client, info.ship);

		if (baseId)
		{
			char baseName[1024] = "";
			pub::GetBaseNickname(baseName, sizeof(baseName), baseId);
			info.base = ToWide(baseName);
		}

		if (systemId)
		{
			char systemName[1024] = "";
			pub::GetSystemNickname(systemName, sizeof(systemName), systemId);
			info.system = ToWide(systemName);
			info.systemId = systemId;
		}

		auto connection = GetConnectionStats(client);
		if (connection.has_error())
			return cpp::fail(Error::PlayerNotLoggedIn); // they are just about to leave
		info.connectionInfo = connection.value();

		info.ip = GetPlayerIP(client);

		info.hostName = ClientInfo[client].hostName;

		return info;
	}

	/** @brief Finds everyone who is playing. */
	std::list<PlayerInfo> GetPlayers()
	{
		std::list<PlayerInfo> players;
		for (const ClientId client : Client::GetClients())
		{
			// There is none for players in the character menu, and for those who are just about to leave
			if (const auto player = GetPlayerInfo(client, false))
				players.push_back(player.value());
		}
		return players;
	}

	/** @brief Finds how good the connection of a player is. */
	cpp::result<DPN_CONNECTION_INFO, Error> GetConnectionStats(ClientId client)
	{
		if (client < 1 || client > MAX_CLIENT_ID)
			return cpp::fail(Error::InvalidClientId);

		CDPClientProxy* directPlayClient = clientProxyArray[client - 1];

		DPN_CONNECTION_INFO connection;
		if (!directPlayClient || !directPlayClient->GetConnectionStats(&connection))
			return cpp::fail(Error::InvalidClientId);

		return connection;
	}

	/** @brief Makes a player an admin. */
	cpp::result<void, Error> SetAdmin(const PlayerRef& player, const std::wstring& rights)
	{
		auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error())
		{
			return cpp::fail(Error::CharacterDoesNotExist);
		}

		const std::string adminFile = Hk::Client::GetAccountFolder(account.value()) + "flhookadmin.ini";
		IniWrite(adminFile, "admin", "rights", ToNarrow(rights));
		return {};
	}

	/** @brief Finds what a player may do as an admin. */
	cpp::result<std::wstring, Error> GetAdmin(const PlayerRef& player)
	{
		auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error())
		{
			return cpp::fail(account.error());
		}

		const std::string adminFile = Hk::Client::GetAccountFolder(account.value()) + "flhookadmin.ini";

		WIN32_FIND_DATA findData;
		HANDLE search = FindFirstFile(adminFile.c_str(), &findData);
		if (search == INVALID_HANDLE_VALUE)
		{
			return cpp::fail(Error::NoAdmin);
		}

		FindClose(search);
		return ToWide(IniGetS(adminFile, "admin", "rights", ""));
	}

	/** @brief Takes all rights of an admin away. */
	cpp::result<void, Error> DelAdmin(const PlayerRef& player)
	{
		auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error())
		{
			return cpp::fail(account.error());
		}

		const std::string adminFile = Hk::Client::GetAccountFolder(account.value()) + "flhookadmin.ini";
		DeleteFile(adminFile.c_str());
		return {};
	}

	/** @brief Stops or allows new NPCs. */
	cpp::result<void, Error> ChangeNPCSpawn(bool disable)
	{
		static PatchList patches;

		bool& isDisabled = CoreGlobals::Get()->disableNpcs;
		if (isDisabled == disable)
			return {};

		if (disable)
		{
			patches.Write(CONTENT_ADDR(0x5987B), {0xEB});
			patches.Write(CONTENT_ADDR(0x59CD3), {0xFF});
		}
		else
			patches.Undo();

		isDisabled = disable;
		return {};
	}

	/** @brief Finds in which state a base is. */
	cpp::result<BaseHealth, Error> GetBaseStatus(const std::wstring& baseName)
	{
		uint baseId = 0;
		pub::GetBaseID(baseId, ToNarrow(baseName).c_str());
		if (!baseId)
		{
			return cpp::fail(Error::InvalidBaseName);
		}

		float currentHealth = 0;
		float maxHealth = 0;

		Universe::IBase const* base = Universe::get_base(baseId);
		pub::SpaceObj::GetHealth(base->lSpaceObjId, currentHealth, maxHealth);
		BaseHealth health = {currentHealth, maxHealth};
		return health;
	}

	/** @brief Finds a fuse, which is an effect that can burn on a ship. */
	Fuse* GetFuseFromID(uint fuseId)
	{
		using GetFuses = void*(__cdecl*)();
		void* fuses = reinterpret_cast<GetFuses>(SRV_ADDR(0x1D390))();

		struct Entry
		{
			std::array<const Entry*, 3> others;
			uint id;
			Fuse* fuse;
		};
		const Entry* entry = nullptr;
		CallMember<void*>(SRV_ADDR(0x35D10), fuses, &entry, &fuseId);
		return entry->id == fuseId ? entry->fuse : nullptr; // if there is none, this is the end of the map
	}

	/** @brief Finds the object of the engine for a ship or a solar. */
	CEqObj* GetEqObjFromObjRW(IObjRW* object)
	{
		return CallVirtual<CEqObj*>(0x150, object);
	}

	/** @brief Lights a fuse on a ship. */
	bool LightFuse(IObjRW* ship, uint fuseId, float start, float lifetime)
	{
		constexpr uint nobody = 0; // has done it
		constexpr uint wholeShip = 0;
		if (!GetFuseFromID(fuseId))
			return false;
		return CallVirtual<bool>(0x1E4, ship, nobody, &fuseId, wholeShip, start, lifetime);
	}

	/** @brief Puts out a fuse on a ship. */
	bool UnLightFuse(IObjRW* ship, uint fuseId)
	{
		constexpr uint wholeShip = 0;
		if (!GetFuseFromID(fuseId))
			return false;
		return CallVirtual<bool>(0x1E8, ship, &fuseId, wholeShip, 0.0f);
	}
} // namespace Hk::Admin
