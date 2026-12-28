#include "Features/AddressBans.hpp"

#include <Wildcard.hpp>
#include <WS2tcpip.h>

namespace AddressBans
{
	/** @brief A search for the host name of a player. */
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

	/**
	 * @brief Takes everything out of a list, which both threads use.
	 * @param lookups The list.
	 * @return What was in the list.
	 */
	static std::list<Lookup> TakeAll(std::list<Lookup>& lookups)
	{
		std::list<Lookup> taken;
		EnterCriticalSection(&lock);
		taken.swap(lookups);
		LeaveCriticalSection(&lock);
		return taken;
	}

	/**
	 * @brief Adds something to a list, which both threads use.
	 * @param lookups The list.
	 * @param lookup The address of a player.
	 */
	static void Add(std::list<Lookup>& lookups, const Lookup& lookup)
	{
		EnterCriticalSection(&lock);
		lookups.push_back(lookup);
		LeaveCriticalSection(&lock);
	}

	/**
	 * @brief Looks up the host names that are waiting, on a thread of its own.
	 * @return Never returns, except after a crash.
	 */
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

	/** @brief Starts the thread that looks up the host names. */
	void Start()
	{
		InitializeCriticalSection(&lock);
		thread = CreateThread(nullptr, 0, LookUpHostNames, nullptr, 0, nullptr);
	}

	/** @brief Stops the thread that looks up the host names. */
	void Stop()
	{
		TerminateThread(thread, 0);
	}

	/**
	 * @brief Kicks a player whose address is in the list of bans in the settings.
	 * @param client The player.
	 * @param addressOrHostName The IP address or the host name.
	 */
	static void KickIfBanned(ClientId client, const std::wstring& addressOrHostName)
	{
		const auto& bans = FLHookConfig::GetConst()->bans;
		for (const auto& ban : bans.banWildcardsAndIPs)
		{
			if (!Wildcard::Fit(ToNarrow(ban).c_str(), ToNarrow(addressOrHostName).c_str()))
				continue;

			AddKickLog(client, ToNarrow(std::format(L"IP/Hostname ban({} matches {})", addressOrHostName, ban)));
			if (bans.banAccountOnMatch)
				Hk::Player::Ban(client, true);
			Hk::Player::Kick(client);
			return;
		}
	}

	/** @brief Checks the address of a player who has just logged in, and has the host name looked up. */
	void CheckAddress(ClientId client, const std::wstring& address)
	{
		KickIfBanned(client, address);
		Add(waiting, {client, ClientInfo[client].connects, address, L""});
	}

	/** @brief Timer: checks the host names that have been found. */
	void CheckHostNames()
	{
		TRY_HOOK
		{
			for (const auto& lookup : TakeAll(found))
			{
				if (lookup.connects != ClientInfo[lookup.client].connects)
					continue; // the player has left

				KickIfBanned(lookup.client, lookup.hostName);
				ClientInfo[lookup.client].hostName = lookup.hostName;
			}
		}
		CATCH_HOOK({})
	}
} // namespace AddressBans
