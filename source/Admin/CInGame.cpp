#include "Global.hpp"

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

void CInGame::ReadRights(const std::string& adminFile)
{
	rights = RIGHT_NOTHING;
	std::string rightsText = IniGetS(adminFile, "admin", "rights", "");

	SetRightsByString(rightsText);
}

std::wstring CInGame::GetAdminName()
{
	return adminName;
}
