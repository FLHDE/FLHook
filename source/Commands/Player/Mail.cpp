#include "Commands/Commands.hpp"

static void ListMail(ClientId client, uint page, bool onlyUnread)
{
	const auto mail = MailManager::i()->GetMail(client, onlyUnread, static_cast<int>(std::max(page, 1u)));
	if (mail.has_error())
	{
		PrintUserCmdText(client, stows(mail.error()));
		return;
	}

	if (mail.value().empty())
	{
		PrintUserCmdText(client, page > 1 ? std::format(L"There is no page {}.", page) : onlyUnread ? L"You have no unread mail." : L"You have no mail.");
		return;
	}

	for (const auto& item : mail.value())
	{
		PrintUserCmdText(client,
		    stows(
		        std::format("{} = {} from {}, {:%F %R}{}", item.id, item.subject, item.author, UnixToSysTime(item.timestamp), item.unread ? " (unread)" : "")));
	}
	PrintUserCmdText(client, L"Type /mail read and a number to read one.");
}

static void UserCmd_Mail(ClientId client, std::optional<uint> page)
{
	ListMail(client, page.value_or(1), false);
}

static void UserCmd_UnreadMail(ClientId client, std::optional<uint> page)
{
	ListMail(client, page.value_or(1), true);
}

static void UserCmd_ReadMail(ClientId client, uint number)
{
	const auto mail = MailManager::i()->GetMailById(client, number);
	if (mail.has_error())
	{
		PrintUserCmdText(client, stows(mail.error()));
		return;
	}

	const auto& item = mail.value();
	PrintUserCmdText(client, std::format(L"From: {}", stows(item.author)));
	PrintUserCmdText(client, std::format(L"Subject: {}", stows(item.subject)));
	PrintUserCmdText(client, std::format(L"Date: {:%F %R}", UnixToSysTime(item.timestamp)));
	PrintUserCmdText(client, stows(item.body));
}

static void UserCmd_DeleteMail(ClientId client, uint number)
{
	const auto result = MailManager::i()->DeleteMail(client, number);
	PrintUserCmdText(client, result.has_error() ? stows(result.error()) : std::format(L"Mail {} is deleted.", number));
}

static void DeleteAllMail(ClientId client, bool onlyRead)
{
	const auto count = MailManager::i()->PurgeAllMail(client, onlyRead);
	PrintUserCmdText(client, count.has_error() ? stows(count.error()) : std::format(L"{} mail deleted.", count.value()));
}

static void UserCmd_DeleteAllMail(ClientId client)
{
	DeleteAllMail(client, false);
}

static void UserCmd_DeleteReadMail(ClientId client)
{
	DeleteAllMail(client, true);
}

std::vector<Command> PlayerCommands::Mail()
{
	return {
	    PlayerCommand(L"/mail", L"[page]", UserCmd_Mail, L"Lists your mail, with the newest first."),
	    PlayerCommand(L"/mail unread", L"[page]", UserCmd_UnreadMail, L"Lists the mail that you have not read yet."),
	    PlayerCommand(L"/mail read", L"<number>", UserCmd_ReadMail, L"Shows a mail. The number is the one that /mail shows."),
	    PlayerCommand(L"/mail delete", L"<number>", UserCmd_DeleteMail, L"Deletes a mail."),
	    PlayerCommand(L"/mail delete read", L"", UserCmd_DeleteReadMail, L"Deletes all mail that you have read."),
	    PlayerCommand(L"/mail delete all", L"", UserCmd_DeleteAllMail, L"Deletes all mail, also what you have not read."),
	};
}
