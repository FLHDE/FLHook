#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Singleton.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <vector>

struct TempBanInfo
{
	std::wstring accountId;
	mstime banStart = 0;
	mstime banEnd = 0;
};

class DLL TempBanManager : public Singleton<TempBanManager>
{
  private:
	std::vector<TempBanInfo> tempBanList;

  public:
	void ClearFinishedTempBans();
	void AddTempBan(ClientId client, uint durationInMin, const std::wstring& reason);
	void AddTempBan(ClientId client, uint durationInMin);
	bool CheckIfTempBanned(ClientId client);
};
