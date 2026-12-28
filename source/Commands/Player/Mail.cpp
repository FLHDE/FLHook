#include "Commands/Commands.hpp"

/**
 * @brief Lists the mail of a player.
 * @param client The player.
 * @param page Which page of the list, starting with 1.
 * @param onlyUnread Whether mail that has been read is left out.
 */
static void ListMail(ClientId client, uint page, bool onlyUnread)
{
	const auto mail = MailManager::Get()->GetMail(client, onlyUnread, static_cast<int>(std::max(page, 1u)));
	if (mail.has_error())
	{
		PrintUserCmdText(client, ToWide(mail.error()));
		return;
	}

	if (mail.value().empty())
	{
		if (page > 1)
			PrintUserCmdText(client, std::format(L"There is no page {}.", page));
		else
			PrintUserCmdText(client, onlyUnread ? L"You have no unread mail." : L"You have no mail.");
		return;
	}

	for (const auto& item : mail.value())
	{
		PrintUserCmdText(client,
		    ToWide(
		        std::format("{} = {} from {}, {:%F %R}{}", item.id, item.subject, item.author, UnixToSysTime(item.timestamp), item.unread ? " (unread)" : "")));
	}
	PrintUserCmdText(client, L"Type /mail read and a number to read one.");
}

/**
 * @brief The command /mail: lists the mail of a player.
 * @param client The player.
 * @param page Which page of the list.
 */
static void UserCmdMail(ClientId client, std::optional<uint> page)
{
	ListMail(client, page.value_or(1), false);
}

/**
 * @brief The command /mail unread: lists the mail that a player has not read yet.
 * @param client The player.
 * @param page Which page of the list.
 */
static void UserCmdUnreadMail(ClientId client, std::optional<uint> page)
{
	ListMail(client, page.value_or(1), true);
}

/**
 * @brief The command /mail read: shows a mail.
 * @param client The player.
 * @param number The number that /mail shows.
 */
static void UserCmdReadMail(ClientId client, uint number)
{
	const auto mail = MailManager::Get()->GetMailById(client, number);
	if (mail.has_error())
	{
		PrintUserCmdText(client, ToWide(mail.error()));
		return;
	}

	const auto& item = mail.value();
	PrintUserCmdText(client, std::format(L"From: {}", ToWide(item.author)));
	PrintUserCmdText(client, std::format(L"Subject: {}", ToWide(item.subject)));
	PrintUserCmdText(client, std::format(L"Date: {:%F %R}", UnixToSysTime(item.timestamp)));
	PrintUserCmdText(client, ToWide(item.body));
}

/**
 * @brief The command /mail delete: deletes a mail.
 * @param client The player.
 * @param number The number that /mail shows.
 */
static void UserCmdDeleteMail(ClientId client, uint number)
{
	const auto result = MailManager::Get()->DeleteMail(client, number);
	PrintUserCmdText(client, result.has_error() ? ToWide(result.error()) : std::format(L"Mail {} is deleted.", number));
}

/**
 * @brief Deletes the mail of a player, and says how many it was.
 * @param client The player.
 * @param onlyRead Whether mail that has not been read stays.
 */
static void DeleteAllMail(ClientId client, bool onlyRead)
{
	const auto count = MailManager::Get()->PurgeAllMail(client, onlyRead);
	PrintUserCmdText(client, count.has_error() ? ToWide(count.error()) : std::format(L"{} mail deleted.", count.value()));
}

/**
 * @brief The command /mail delete all: deletes all mail, also what has not been read.
 * @param client The player.
 */
static void UserCmdDeleteAllMail(ClientId client)
{
	DeleteAllMail(client, false);
}

/**
 * @brief The command /mail delete read: deletes all mail that has been read.
 * @param client The player.
 */
static void UserCmdDeleteReadMail(ClientId client)
{
	DeleteAllMail(client, true);
}

/** @brief The commands for mail. */
std::vector<Command> PlayerCommands::Mail()
{
	return {
	    PlayerCommand(L"/mail", L"[page]", UserCmdMail, L"Lists your mail, with the newest first."),
	    PlayerCommand(L"/mail unread", L"[page]", UserCmdUnreadMail, L"Lists the mail that you have not read yet."),
	    PlayerCommand(L"/mail read", L"<number>", UserCmdReadMail, L"Shows a mail. The number is the one that /mail shows."),
	    PlayerCommand(L"/mail delete", L"<number>", UserCmdDeleteMail, L"Deletes a mail."),
	    PlayerCommand(L"/mail delete read", L"", UserCmdDeleteReadMail, L"Deletes all mail that you have read."),
	    PlayerCommand(L"/mail delete all", L"", UserCmdDeleteAllMail, L"Deletes all mail, also what you have not read."),
	};
}
