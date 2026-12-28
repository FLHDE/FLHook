#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Singleton.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <vector>

/** @brief Somebody who can't connect for a while. */
struct TempBanInfo
{
	std::wstring accountId;
	mstime banStart = 0;
	mstime banEnd = 0;
};

/** @brief Bans players for some minutes. */
class DLL TempBanManager : public Singleton<TempBanManager>
{
  private:
	std::vector<TempBanInfo> bans;

  public:
	/** @brief Forgets the bans whose time is over. */
	void ClearFinishedTempBans();

	/**
	 * @brief Bans a player for some time.
	 * @param client The player.
	 * @param durationInMinutes For how many minutes.
	 * @param reason The reason.
	 */
	void AddTempBan(ClientId client, uint durationInMinutes, const std::wstring& reason);

	/**
	 * @brief Bans a player for some time.
	 * @param client The player.
	 * @param durationInMinutes For how many minutes.
	 */
	void AddTempBan(ClientId client, uint durationInMinutes);

	/**
	 * @brief Checks whether a player is banned for some time.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool CheckIfTempBanned(ClientId client);
};
