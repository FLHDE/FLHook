#include "Global.hpp"
#include "Commands/Commands.hpp"

/** @brief Runs a command, and writes to the log who has typed it. */
void CCmds::ExecuteCommandString(const std::wstring& text)
{
	const auto log = [this](const std::string& line) {
		if (IsProgram())
			AddLog(LogType::SocketCmds, LogLevel::Info, line);
		AddLog(LogType::AdminCmds, LogLevel::Info, line);
	};

	hasAnswered_ = false;
	try
	{
		log(std::format("{}: {}", ToNarrow(GetAdminName()), ToNarrow(text)));
		if (const bool plugins = CallPluginsBefore(HookedCall::FLHook__AdminCommand__Process, this, text); !plugins)
			AdminCmdProcess(this, text);
		log("finished");
	}
	catch (...)
	{
		log("exception");
		Fail("This command did not work. The logs can have more about it.");
	}
}

/** @brief Sets what this admin may do. */
void CCmds::SetRightsByString(const std::string& rightsText)
{
	rights = RIGHT_NOTHING;
	std::string lowerRights = ToLower(rightsText);
	if (lowerRights.find("superadmin") != -1)
		rights |= RIGHT_SUPERADMIN;
	if (lowerRights.find("cash") != -1)
		rights |= RIGHT_CASH;
	if (lowerRights.find("kickban") != -1)
		rights |= RIGHT_KICKBAN;
	if (lowerRights.find("beamkill") != -1)
		rights |= RIGHT_BEAMKILL;
	if (lowerRights.find("msg") != -1)
		rights |= RIGHT_MSG;
	if (lowerRights.find("other") != -1)
		rights |= RIGHT_OTHER;
	if (lowerRights.find("cargo") != -1)
		rights |= RIGHT_CARGO;
	if (lowerRights.find("characters") != -1)
		rights |= RIGHT_CHARACTERS;
	if (lowerRights.find("settings") != -1)
		rights |= RIGHT_SETTINGS;
	if (lowerRights.find("reputation") != -1)
		rights |= RIGHT_REPUTATION;
	if (lowerRights.find("plugins") != -1)
		rights |= RIGHT_PLUGINS;
	if (lowerRights.find("eventmode") != -1)
		rights |= RIGHT_EVENTMODE;
	if (lowerRights.find("special1") != -1)
		rights |= RIGHT_SPECIAL1;
	if (lowerRights.find("special2") != -1)
		rights |= RIGHT_SPECIAL2;
	if (lowerRights.find("special3") != -1)
		rights |= RIGHT_SPECIAL3;
}

/** @brief Answers a command. */
void CCmds::Print(const std::string& text)
{
	hasAnswered_ = true;
	DoPrint(text);
}

/** @brief Answers a command. */
void CCmds::Print(const std::string& forPrograms, const std::string& forPeople)
{
	Print(IsProgram() ? forPrograms : forPeople);
}

/** @brief Answers that the command worked, after everything else was printed. */
void CCmds::Ok()
{
	if (IsProgram())
		DoPrint("OK");
	else if (!hasAnswered_)
		Print("Done.");
}

/** @brief Answers that the command did not work. */
void CCmds::Fail(const std::string& reason)
{
	hasAnswered_ = true;
	if (IsProgram())
		DoPrint("ERR " + reason);
	else
		DoPrintError(reason);
}

/** @brief Answers that the command did not work. */
void CCmds::PrintError(Error err)
{
	const auto reason = ToNarrow(Hk::Err::ErrGetText(err));
	if (IsProgram())
		Print("ERR: " + reason);
	else
		Fail(reason);
}
