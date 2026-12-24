#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Helpers.hpp"

namespace Hk::Admin
{
	/// The function of an interface of DirectPlay that has this number
	template<typename Function>
	static Function GetFunction(void* interfacePointer, int number)
	{
		return (*static_cast<Function**>(interfacePointer))[number];
	}

	std::wstring GetPlayerIP(ClientId client)
	{
		const auto* connection = reinterpret_cast<const char*>(clientProxyArray[client - 1]);
		if (!connection)
			return L"";

		void* server = *reinterpret_cast<void**>(reinterpret_cast<char*>(cdpSrv) + 4);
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

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<PlayerInfo, Error> GetPlayerInfo(const std::variant<uint, std::wstring>& player, bool bAlsoCharmenu)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || (Hk::Client::IsInCharSelectMenu(client) && !bAlsoCharmenu))
			return cpp::fail(Error::PlayerNotLoggedIn);

		PlayerInfo pi;
		const wchar_t* wszActiveCharname = ToWChar(Players.GetActiveCharacterName(client));

		pi.client = client;
		pi.character = wszActiveCharname ? wszActiveCharname : L"";
		pi.wscBase = pi.wscSystem = L"";

		uint iBase = 0;
		uint iSystem = 0;
		pub::Player::GetBase(client, iBase);
		pub::Player::GetSystem(client, iSystem);
		pub::Player::GetShip(client, pi.ship);

		if (iBase)
		{
			char szBasename[1024] = "";
			pub::GetBaseNickname(szBasename, sizeof(szBasename), iBase);
			pi.wscBase = stows(szBasename);
		}

		if (iSystem)
		{
			char szSystemname[1024] = "";
			pub::GetSystemNickname(szSystemname, sizeof(szSystemname), iSystem);
			pi.wscSystem = stows(szSystemname);
			pi.iSystem = iSystem;
		}

		// get ping
		auto ci = GetConnectionStats(client);
		if (ci.has_error())
		{
			AddLog(LogType::Normal, LogLevel::Warn, wstos(Hk::Err::ErrGetText(ci.error())));
			return cpp::fail(Error::PlayerNotLoggedIn);
		}
		pi.connectionInfo = ci.value();

		// get ip
		pi.wscIP = GetPlayerIP(client);

		pi.wscHostname = ClientInfo[client].wscHostname;

		return pi;
	}

	std::list<PlayerInfo> GetPlayers()
	{
		std::list<PlayerInfo> players;
		PlayerData* data = nullptr;
		while ((data = Players.traverse_active(data)))
		{
			// There is none for players in the character menu, and for those who are just about to leave
			if (const auto player = GetPlayerInfo(static_cast<uint>(data->iOnlineId), false))
				players.push_back(player.value());
		}
		return players;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<DPN_CONNECTION_INFO, Error> GetConnectionStats(ClientId client)
	{
		if (client < 1 || client > MaxClientId)
			return cpp::fail(Error::InvalidClientId);

		CDPClientProxy* cdpClient = clientProxyArray[client - 1];

		DPN_CONNECTION_INFO ci;
		if (!cdpClient || !cdpClient->GetConnectionStats(&ci))
			return cpp::fail(Error::InvalidClientId);

		return ci;
	}
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> SetAdmin(const std::variant<uint, std::wstring>& player, const std::wstring& wscRights)
	{
		auto acc = Hk::Client::ExtractAccount(player);
		if (acc.has_error())
		{
			return cpp::fail(Error::CharacterDoesNotExist);
		}

		const std::string scAdminFile = Hk::Client::GetAccountFolder(acc.value()) + "flhookadmin.ini";
		IniWrite(scAdminFile, "admin", "rights", wstos(wscRights));
		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<std::wstring, Error> GetAdmin(const std::variant<uint, std::wstring>& player)
	{
		auto acc = Hk::Client::ExtractAccount(player);
		if (acc.has_error())
		{
			return cpp::fail(acc.error());
		}

		const std::string scAdminFile = Hk::Client::GetAccountFolder(acc.value()) + "flhookadmin.ini";

		WIN32_FIND_DATA fd;
		HANDLE hFind = FindFirstFile(scAdminFile.c_str(), &fd);
		if (hFind == INVALID_HANDLE_VALUE)
		{
			return cpp::fail(Error::NoAdmin);
		}

		FindClose(hFind);
		return stows(IniGetS(scAdminFile, "admin", "rights", ""));
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> DelAdmin(const std::variant<uint, std::wstring>& player)
	{
		auto acc = Hk::Client::ExtractAccount(player);
		if (acc.has_error())
		{
			return cpp::fail(acc.error());
		}

		const std::string scAdminFile = Hk::Client::GetAccountFolder(acc.value()) + "flhookadmin.ini";
		DeleteFile(scAdminFile.c_str());
		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> ChangeNPCSpawn(bool bDisable)
	{
		static PatchList patches;

		bool& isDisabled = CoreGlobals::i()->disableNpcs;
		if (isDisabled == bDisable)
			return {};

		if (bDisable)
		{
			patches.Write(CONTENT_ADDR(0x5987B), {0xEB});
			patches.Write(CONTENT_ADDR(0x59CD3), {0xFF});
		}
		else
			patches.Undo();

		isDisabled = bDisable;
		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<BaseHealth, Error> GetBaseStatus(const std::wstring& wscBasename)
	{
		uint baseId = 0;
		pub::GetBaseID(baseId, wstos(wscBasename).c_str());
		if (!baseId)
		{
			return cpp::fail(Error::InvalidBaseName);
		}

		float curHealth = 0;
		float maxHealth = 0;

		Universe::IBase const* base = Universe::get_base(baseId);
		pub::SpaceObj::GetHealth(base->lSpaceObjId, curHealth, maxHealth);
		BaseHealth bh = {curHealth, maxHealth};
		return bh;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	Fuse* GetFuseFromID(uint iFuseId)
	{
		using GetFuses = void*(__cdecl*)();
		void* fuses = reinterpret_cast<GetFuses>(SRV_ADDR(0x1D390))();

		const char* entry = nullptr;
		CallMember<void*>(SRV_ADDR(0x35D10), fuses, &entry, &iFuseId);
		return *reinterpret_cast<Fuse* const*>(entry + 0x10);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/// Return the CEqObj from the IObjRW
	CEqObj* GetEqObjFromObjRW(IObjRW* objRW)
	{
		return CallVirtual<CEqObj*>(0x150, objRW);
	}

	bool LightFuse(IObjRW* ship, uint iFuseId, float fDelay, float fLifetime, float fSkip)
	{
		constexpr uint wholeShip = 0;
		return CallVirtual<bool>(0x1E4, ship, fLifetime, &iFuseId, wholeShip, fDelay, fSkip);
	}

	// Returns true if a fuse was unlit
	bool UnLightFuse(IObjRW* ship, uint iFuseId)
	{
		constexpr uint wholeShip = 0;
		return CallVirtual<bool>(0x1E8, ship, &iFuseId, wholeShip, 0.0f);
	}
} // namespace Hk::Admin
