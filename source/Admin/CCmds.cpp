#include "Global.hpp"
#include "Commands/Commands.hpp"

/** @brief What an admin can be allowed to do, in the order of the guide. */
static constexpr std::pair<std::string_view, AdminRights> RIGHTS[] = {
    {"superadmin", RIGHT_SUPERADMIN},
    {"kickban", RIGHT_KICKBAN},
    {"msg", RIGHT_MSG},
    {"beamkill", RIGHT_BEAMKILL},
    {"cash", RIGHT_CASH},
    {"cargo", RIGHT_CARGO},
    {"reputation", RIGHT_REPUTATION},
    {"characters", RIGHT_CHARACTERS},
    {"settings", RIGHT_SETTINGS},
    {"plugins", RIGHT_PLUGINS},
    {"eventmode", RIGHT_EVENTMODE},
    {"other", RIGHT_OTHER},
    {"special1", RIGHT_SPECIAL1},
    {"special2", RIGHT_SPECIAL2},
    {"special3", RIGHT_SPECIAL3},
};

/** @brief Finds the names of the rights. */
std::vector<std::wstring> GetRightNames()
{
	std::vector<std::wstring> names;
	for (const auto& [name, right] : RIGHTS)
		names.push_back(ToWide(std::string(name)));
	return names;
}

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
	const auto lowerRights = ToLower(rightsText);
	for (const auto& [name, right] : RIGHTS)
	{
		if (lowerRights.find(name) != std::string::npos)
			rights |= right;
	}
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
