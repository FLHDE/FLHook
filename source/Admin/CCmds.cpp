#include "Global.hpp"
#include "Features/Commands.hpp"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

std::wstring CCmds::ArgCharname(uint iArg)
{
	std::wstring wscArg = GetParam(wscCurCmdString, ' ', iArg);

	const auto getTargetedPlayer = [this]() -> std::wstring {
		const auto target = Hk::Player::GetTargetClientID(this->GetAdminName());
		return target.has_value() ? L"id " + std::to_wstring(target.value()) : L"";
	};

	if (iArg == 1)
	{
		if (bId)
			return wscArg.replace(0, 0, L"id ");
		else if (bShortCut)
			return wscArg.replace(0, 0, L"sc ");
		else if (bSelf)
			return this->GetAdminName();
		else if (bTarget)
			return getTargetedPlayer();
	}

	{
		if (wscArg == L">s")
			return this->GetAdminName();
		else if (wscArg.starts_with(L">i"))
			return L"id " + wscArg.substr(2);
		else if (wscArg == L">t")
			return getTargetedPlayer();
		else
			return wscArg;
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CCmds::ArgInt(uint iArg) const
{
	std::wstring wscArg = GetParam(wscCurCmdString, ' ', iArg);

	return ToInt(wscArg);
}

uint CCmds::ArgUInt(uint iArg) const
{
	std::wstring wscArg = GetParam(wscCurCmdString, ' ', iArg);

	return ToUInt(wscArg);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

float CCmds::ArgFloat(uint iArg) const
{
	std::wstring wscArg = GetParam(wscCurCmdString, ' ', iArg);
	return ToFloat(wscArg);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

std::wstring CCmds::ArgStr(uint iArg) const
{
	std::wstring wscArg = GetParam(wscCurCmdString, ' ', iArg);

	return wscArg;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

std::wstring CCmds::ArgStrToEnd(uint iArg)
{
	for (uint i = 0, iCurArg = 0; (i < wscCurCmdString.length()); i++)
	{
		if (wscCurCmdString[i] == ' ')
		{
			iCurArg++;

			if (iCurArg == iArg)
				return wscCurCmdString.substr(i + 1);

			while (((i + 1) < wscCurCmdString.length()) && (wscCurCmdString[i + 1] == ' '))
				i++; // skip "whitechar"
		}
	}

	return L"";
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CCmds::ExecuteCommandString(const std::wstring& wscCmdStr)
{
	// check if command was sent by a socket connection
	bool bSocket = false;
	std::wstring wscAdminName = GetAdminName();

	if (wscAdminName.starts_with(L"Socket connection"))
	{
		bSocket = true;
	}

	try
	{
		if (bSocket)
			AddLog(LogType::SocketCmds, LogLevel::Info, std::format("{}: {}", wstos(wscAdminName), wstos(wscCmdStr)));

		AddLog(LogType::AdminCmds, LogLevel::Info, std::format("{}: {}", wstos(wscAdminName), wstos(wscCmdStr)));

		bId = false;
		bShortCut = false;
		bSelf = false;
		bTarget = false;
		wscCurCmdString = wscCmdStr;

		std::wstring wscCmd = ToLower(GetParam(wscCmdStr, ' ', 0));
		if (wscCmd.empty())
		{
			Print("ERR unknown command");
			return;
		}

		if (wscCmd[wscCmd.length() - 1] == '$')
		{
			bId = true;
			wscCmd.erase(wscCmd.length() - 1, 1);
		}
		else if (wscCmd[wscCmd.length() - 1] == '&')
		{
			bShortCut = true;
			wscCmd.erase(wscCmd.length() - 1, 1);
		}
		else if (wscCmd[wscCmd.length() - 1] == '!')
		{
			bSelf = true;
			wscCurCmdString.insert(wscCmd.length() - 1, L" ");
			wscCmd.erase(wscCmd.length() - 1, 1);
		}
		else if (wscCmd[wscCmd.length() - 1] == '?')
		{
			bTarget = true;
			wscCurCmdString.insert(wscCmd.length() - 1, L" ");
			wscCmd.erase(wscCmd.length() - 1, 1);
		}

		if (const bool plugins = CallPluginsBefore(HookedCall::FLHook__AdminCommand__Process, this, wscCmd); !plugins)
			AdminCmd_Process(this, wscCmd, ArgStrToEnd(1));

		if (bSocket)
		{
			AddLog(LogType::SocketCmds, LogLevel::Info, "finished");
		}
		else
		{
			AddLog(LogType::AdminCmds, LogLevel::Info, "finished");
		}
	}
	catch (...)
	{
		if (bSocket)
			AddLog(LogType::SocketCmds, LogLevel::Info, "exception");
		AddLog(LogType::AdminCmds, LogLevel::Info, "exception");
		Print("ERR exception occured");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CCmds::SetRightsByString(const std::string& scRights)
{
	rights = RIGHT_NOTHING;
	std::string scRightStr = ToLower(scRights);
	if (scRightStr.find("superadmin") != -1)
		rights |= RIGHT_SUPERADMIN;
	if (scRightStr.find("cash") != -1)
		rights |= RIGHT_CASH;
	if (scRightStr.find("kickban") != -1)
		rights |= RIGHT_KICKBAN;
	if (scRightStr.find("beamkill") != -1)
		rights |= RIGHT_BEAMKILL;
	if (scRightStr.find("msg") != -1)
		rights |= RIGHT_MSG;
	if (scRightStr.find("other") != -1)
		rights |= RIGHT_OTHER;
	if (scRightStr.find("cargo") != -1)
		rights |= RIGHT_CARGO;
	if (scRightStr.find("characters") != -1)
		rights |= RIGHT_CHARACTERS;
	if (scRightStr.find("settings") != -1)
		rights |= RIGHT_SETTINGS;
	if (scRightStr.find("reputation") != -1)
		rights |= RIGHT_REPUTATION;
	if (scRightStr.find("plugins") != -1)
		rights |= RIGHT_PLUGINS;
	if (scRightStr.find("eventmode") != -1)
		rights |= RIGHT_EVENTMODE;
	if (scRightStr.find("special1") != -1)
		rights |= RIGHT_SPECIAL1;
	if (scRightStr.find("special2") != -1)
		rights |= RIGHT_SPECIAL2;
	if (scRightStr.find("special3") != -1)
		rights |= RIGHT_SPECIAL3;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CCmds::PrintError(Error err)
{
	Print(std::format("ERR: {}", wstos(Hk::Err::ErrGetText(err))));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CCmds::Print(const std::string& text)
{
	DoPrint(text);
}
