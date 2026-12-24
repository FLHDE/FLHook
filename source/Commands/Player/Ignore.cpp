#include "Commands/Commands.hpp"

static void SaveIgnoreList(ClientId client)
{
	const std::string file = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniDelSection(file, "IgnoreList");
	int number = 1;
	for (const auto& [name, flags] : ClientInfo[client].lstIgnore)
		IniWriteW(file, "IgnoreList", std::to_string(number++), std::format(L"{} {}", name, flags));
}

static std::wstring DescribeIgnored(const IGNORE_INFO& ignored)
{
	const bool isTag = ignored.wscFlags.find(L'i') != std::wstring::npos;
	const bool onlyPrivate = ignored.wscFlags.find(L'p') != std::wstring::npos;
	return (isTag ? L"everyone with " + ignored.character + L" in their name" : ignored.character) + (onlyPrivate ? L" (only private messages)" : L"");
}

static void ShowIgnored(ClientId client)
{
	const auto& list = ClientInfo[client].lstIgnore;
	if (list.empty())
	{
		PrintUserCmdText(client, L"You ignore nobody. Type /ignore <player> to no longer see what someone writes.");
		return;
	}

	PrintUserCmdText(client, L"You ignore:");
	int number = 1;
	for (const auto& ignored : list)
		PrintUserCmdText(client, std::format(L"{} = {}", number++, DescribeIgnored(ignored)));
	PrintUserCmdText(client, L"Type /unignore and a number to read them again.");
}

enum class IgnoredMessages
{
	Private,
};

static void AddToIgnoreList(ClientId client, const std::wstring& name, const std::wstring& flags)
{
	constexpr size_t MAXIMUM = 100; // so that nobody can fill the disk

	auto& list = ClientInfo[client].lstIgnore;
	if (list.size() >= MAXIMUM)
	{
		PrintUserCmdText(client, L"You already ignore too many players. Type /ignore to see them, and /unignore to remove one.");
		return;
	}

	std::erase_if(list, [&name](const IGNORE_INFO& ignored) { return ToLower(ignored.character) == ToLower(name); });
	list.push_back({name, flags});
	SaveIgnoreList(client);
	PrintUserCmdText(client, std::format(L"You now ignore {}.", DescribeIgnored(list.back())));
}

static void UserCmd_Ignore(ClientId client, const std::optional<CharacterName>& player, std::optional<IgnoredMessages> onlyPrivate)
{
	if (!player)
		ShowIgnored(client);
	else if (!Hk::Client::GetAccountByCharName(*player))
		PrintUserCmdText(client, std::format(L"There is no player {}.", *player));
	else
		AddToIgnoreList(client, *player, onlyPrivate ? L"p" : L"");
}

static void UserCmd_IgnoreTag(ClientId client, const std::wstring& tag, std::optional<IgnoredMessages> onlyPrivate)
{
	AddToIgnoreList(client, tag, onlyPrivate ? L"pi" : L"i");
}

static void UserCmd_Unignore(ClientId client, uint number)
{
	auto& list = ClientInfo[client].lstIgnore;
	if (number < 1 || number > list.size())
	{
		PrintUserCmdText(client, std::format(L"There is no number {} in your list. Type /ignore to see it.", number));
		return;
	}

	const auto ignored = std::next(list.begin(), number - 1);
	PrintUserCmdText(client, std::format(L"You no longer ignore {}.", DescribeIgnored(*ignored)));
	list.erase(ignored);
	SaveIgnoreList(client);
}

static void UserCmd_UnignoreAll(ClientId client)
{
	ClientInfo[client].lstIgnore.clear();
	SaveIgnoreList(client);
	PrintUserCmdText(client, L"You ignore nobody now.");
}

std::vector<Command> PlayerCommands::Ignore()
{
	return {
	    PlayerCommand(L"/ignore",
	        L"[player] [private]",
	        UserCmd_Ignore,
	        L"Hides what a player writes, or only their private messages. Without a player, it shows whom you ignore."),
	    PlayerCommand(L"/ignore tag", L"<tag> [private]", UserCmd_IgnoreTag, L"Hides what everyone writes who has this in their name."),
	    PlayerCommand(L"/unignore", L"<number>", UserCmd_Unignore, L"Shows again what a player writes. The number is the one that /ignore shows."),
	    PlayerCommand(L"/unignore all", L"", UserCmd_UnignoreAll, L"Shows again what all players write."),
	};
}
