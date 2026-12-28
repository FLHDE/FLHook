#include "Commands/Commands.hpp"

/**
 * @brief Writes whom a player ignores to the settings of the account.
 * @param client The player.
 */
static void SaveIgnoreList(ClientId client)
{
	const std::string file = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniDelSection(file, "IgnoreList");
	int number = 1;
	for (const auto& [name, flags] : ClientInfo[client].ignoreList)
		IniWriteW(file, "IgnoreList", std::to_string(number++), std::format(L"{} {}", name, flags));
}

/**
 * @brief Describes whom a player ignores.
 * @param ignored One entry of the list.
 * @return The text for the player.
 */
static std::wstring DescribeIgnored(const IgnoreInfo& ignored)
{
	const bool isTag = ignored.flags.find(L'i') != std::wstring::npos;
	const bool onlyPrivate = ignored.flags.find(L'p') != std::wstring::npos;
	return (isTag ? L"everyone with " + ignored.character + L" in their name" : ignored.character) + (onlyPrivate ? L" (only private messages)" : L"");
}

/**
 * @brief Lists whom a player ignores.
 * @param client The player.
 */
static void ShowIgnored(ClientId client)
{
	const auto& list = ClientInfo[client].ignoreList;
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

/** @brief Which messages are ignored, if not all of them. */
enum class IgnoredMessages
{
	Private,
};

/**
 * @brief Adds someone to the list of those whom a player ignores.
 * @param client The player.
 * @param name The name, or a part of it.
 * @param flags The letter "i" for a part of a name, and "p" for only private messages.
 */
static void AddToIgnoreList(ClientId client, const std::wstring& name, const std::wstring& flags)
{
	constexpr size_t MAXIMUM = 100; // so that nobody can fill the disk

	auto& list = ClientInfo[client].ignoreList;
	if (list.size() >= MAXIMUM)
	{
		PrintUserCmdText(client, L"You already ignore too many players. Type /ignore to see them, and /unignore to remove one.");
		return;
	}

	std::erase_if(list, [&name](const IgnoreInfo& ignored) { return ToLower(ignored.character) == ToLower(name); });
	list.emplace_back(name, flags);
	SaveIgnoreList(client);
	PrintUserCmdText(client, std::format(L"You now ignore {}.", DescribeIgnored(list.back())));
}

/**
 * @brief The command /ignore: hides what somebody writes, or lists whom the player ignores.
 * @param client The player.
 * @param player Who is ignored.
 * @param onlyPrivate Whether only private messages are hidden.
 */
static void UserCmdIgnore(ClientId client, const std::optional<CharacterName>& player, std::optional<IgnoredMessages> onlyPrivate)
{
	if (!player)
		ShowIgnored(client);
	else if (!Hk::Client::GetAccountByCharName(*player))
		PrintUserCmdText(client, std::format(L"There is no player {}.", *player));
	else
		AddToIgnoreList(client, *player, onlyPrivate ? L"p" : L"");
}

/**
 * @brief The command /ignore tag: hides what everyone writes who has this in their name.
 * @param client The player.
 * @param tag The part of the name.
 * @param onlyPrivate Whether only private messages are hidden.
 */
static void UserCmdIgnoreTag(ClientId client, const std::wstring& tag, std::optional<IgnoredMessages> onlyPrivate)
{
	AddToIgnoreList(client, tag, onlyPrivate ? L"pi" : L"i");
}

/**
 * @brief The command /unignore: shows again what somebody writes.
 * @param client The player.
 * @param number The number that /ignore shows.
 */
static void UserCmdUnignore(ClientId client, uint number)
{
	auto& list = ClientInfo[client].ignoreList;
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

/**
 * @brief The command /unignore all: shows again what everyone writes.
 * @param client The player.
 */
static void UserCmdUnignoreAll(ClientId client)
{
	ClientInfo[client].ignoreList.clear();
	SaveIgnoreList(client);
	PrintUserCmdText(client, L"You ignore nobody now.");
}

/** @brief The commands to ignore others. */
std::vector<Command> PlayerCommands::Ignore()
{
	return {
	    PlayerCommand(L"/ignore",
	        L"[player] [private]",
	        UserCmdIgnore,
	        L"Hides what a player writes, or only their private messages. Without a player, it shows whom you ignore."),
	    PlayerCommand(L"/ignore tag", L"<tag> [private]", UserCmdIgnoreTag, L"Hides what everyone writes who has this in their name."),
	    PlayerCommand(L"/unignore", L"<number>", UserCmdUnignore, L"Shows again what a player writes. The number is the one that /ignore shows."),
	    PlayerCommand(L"/unignore all", L"", UserCmdUnignoreAll, L"Shows again what all players write."),
	};
}
