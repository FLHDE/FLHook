#include "CConsole.h"

// I hate this
void CConsole::DoPrint(const std::string& text)
{
	if (text.starts_with("ERROR"))
	{
		Console::ConErr(ReplaceStr(text, "ERROR", ""));
	}
	else if (text.starts_with("error"))
	{
		Console::ConErr(ReplaceStr(text, "error", ""));
	}
	else if (text.starts_with("Error"))
	{
		Console::ConErr(ReplaceStr(text, "Error", ""));
	}
	else if (text.starts_with("ERR"))
	{
		Console::ConErr(ReplaceStr(text, "ERR", ""));
	}
	else if (text.starts_with("err"))
	{
		Console::ConErr(ReplaceStr(text, "err", ""));
	}
	else
		Console::ConPrint(text);
}

std::wstring CConsole::GetAdminName()
{
	return L"Admin console";
}
