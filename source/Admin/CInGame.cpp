#include "Global.hpp"

void CInGame::DoPrint(const std::string& text)
{
	// Each line is a message of its own
	std::wistringstream lines(stows(text));
	for (std::wstring line; std::getline(lines, line);)
	{
		if (!line.empty())
			Hk::Message::FMsg(
			    client, std::format(L"<TRA data=\"{}\" mask=\"-1\"/><TEXT>{}</TEXT>", FLHookConfig::i()->messages.msgStyle.adminCmdStyle, XMLText(line)));
	}
}

void CInGame::ReadRights(const std::string& scAdminFile)
{
	rights = RIGHT_NOTHING;
	std::string scRights = IniGetS(scAdminFile, "admin", "rights", "");

	SetRightsByString(scRights);
}

std::wstring CInGame::GetAdminName()
{
	return wscAdminName;
}
