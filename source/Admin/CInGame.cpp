#include "Global.hpp"

/** @brief Sends an answer as it is. */
void CInGame::DoPrint(const std::string& text)
{
	// Each line is a message of its own
	std::wistringstream lines(ToWide(text));
	for (std::wstring line; std::getline(lines, line);)
	{
		if (!line.empty())
			Hk::Message::FMsg(client, FLHookConfig::Get()->messages.styles.adminCommands.Apply(line));
	}
}

/** @brief Reads what this admin may do. */
void CInGame::ReadRights(const std::string& adminFile)
{
	rights = RIGHT_NOTHING;
	std::string rightsText = IniGetS(adminFile, "admin", "rights", "");

	SetRightsByString(rightsText);
}

/** @brief Who this is, for the log. */
std::wstring CInGame::GetAdminName()
{
	return adminName;
}
