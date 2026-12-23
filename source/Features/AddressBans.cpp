#include "Features/AddressBans.hpp"

#include <Wildcard.hpp>
#include <WS2tcpip.h>

namespace AddressBans
{
	struct Lookup
	{
		ClientId client;
		uint connects; // to notice when another player has this client ID by now
		std::wstring address;
		std::wstring hostName;
	};

	static CRITICAL_SECTION lock; // for the two lists
	static std::list<Lookup> waiting;
	static std::list<Lookup> found;
	static HANDLE thread;

	/// Takes everything out of the list.
	static std::list<Lookup> TakeAll(std::list<Lookup>& lookups)
	{
		std::list<Lookup> taken;
		EnterCriticalSection(&lock);
		taken.swap(lookups);
		LeaveCriticalSection(&lock);
		return taken;
	}

	static void Add(std::list<Lookup>& lookups, const Lookup& lookup)
	{
		EnterCriticalSection(&lock);
		lookups.push_back(lookup);
		LeaveCriticalSection(&lock);
	}

	static DWORD WINAPI LookUpHostNames(LPVOID /*unused*/)
	{
		TRY_HOOK
		{
			while (true)
			{
				for (auto& lookup : TakeAll(waiting))
				{
					SOCKADDR_IN address {AF_INET, 2302, {}, {0}};
					InetPtonW(AF_INET, lookup.address.c_str(), &address.sin_addr);

					wchar_t hostName[255];
					if (GetNameInfoW(reinterpret_cast<const SOCKADDR*>(&address), sizeof(address), hostName, std::size(hostName), nullptr, 0, 0) != 0)
						continue;

					lookup.hostName = hostName;
					if (!lookup.hostName.empty())
						Add(found, lookup);
				}

				Sleep(50);
			}
		}
		CATCH_HOOK({})

		return 0;
	}

	void Start()
	{
		InitializeCriticalSection(&lock);
		thread = CreateThread(nullptr, 0, LookUpHostNames, nullptr, 0, nullptr);
	}

	void Stop()
	{
		TerminateThread(thread, 0);
	}

	static void KickIfBanned(ClientId client, const std::wstring& addressOrHostName)
	{
		const auto& bans = FLHookConfig::c()->bans;
		for (const auto& ban : bans.banWildcardsAndIPs)
		{
			if (!Wildcard::Fit(wstos(ban).c_str(), wstos(addressOrHostName).c_str()))
				continue;

			AddKickLog(client, wstos(std::format(L"IP/Hostname ban({} matches {})", addressOrHostName, ban)));
			if (bans.banAccountOnMatch)
				Hk::Player::Ban(client, true);
			Hk::Player::Kick(client);
			return;
		}
	}

	void CheckAddress(ClientId client, const std::wstring& address)
	{
		KickIfBanned(client, address);
		Add(waiting, {client, ClientInfo[client].iConnects, address, L""});
	}

	void CheckHostNames()
	{
		TRY_HOOK
		{
			for (const auto& lookup : TakeAll(found))
			{
				if (lookup.connects != ClientInfo[lookup.client].iConnects)
					continue; // the player has left

				KickIfBanned(lookup.client, lookup.hostName);
				ClientInfo[lookup.client].wscHostname = lookup.hostName;
			}
		}
		CATCH_HOOK({})
	}
} // namespace AddressBans
