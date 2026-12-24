#include "Global.hpp"
#include "Features/Commands.hpp"

void CCmds::ExecuteCommandString(const std::wstring& text)
{
	const auto log = [this](const std::string& line) {
		if (IsProgram())
			AddLog(LogType::SocketCmds, LogLevel::Info, line);
		AddLog(LogType::AdminCmds, LogLevel::Info, line);
	};

	try
	{
		log(std::format("{}: {}", wstos(GetAdminName()), wstos(text)));
		if (const bool plugins = CallPluginsBefore(HookedCall::FLHook__AdminCommand__Process, this, text); !plugins)
			AdminCmd_Process(this, text);
		log("finished");
	}
	catch (...)
	{
		log("exception");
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
