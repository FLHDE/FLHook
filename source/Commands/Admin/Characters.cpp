#include "Commands/Commands.hpp"

/**
 * @brief The command getcash: shows how many credits a character has.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetCash(CCmds* admin, const CharacterName& player)
{
	if (const auto cash = Hk::Player::GetCash(player); !admin->HasFailed(cash))
		admin->Print(std::format("cash={}\nOK\n", cash.value()), std::format("{} has {} credits.", wstos(player), wstos(ToMoneyStr(cash.value()))));
}

/**
 * @brief The command setcash: sets how many credits a character has.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param amount The number of credits.
 */
static void SetCash(CCmds* admin, const CharacterName& player, Credits amount)
{
	const auto cash = Hk::Player::GetCash(player);
	if (admin->HasFailed(cash))
		return;

	Hk::Player::AdjustCash(player, amount - cash.value());
	GetCash(admin, player);
}

/**
 * @brief The command addcash: gives credits to a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param amount The number of credits.
 */
static void AddCash(CCmds* admin, const CharacterName& player, Credits amount)
{
	if (!admin->HasFailed(Hk::Player::AddCash(player, amount)))
		GetCash(admin, player);
}

/**
 * @brief The command resetrep: sets the reputation of a character back to that of a new one.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void ResetRep(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::ResetRep(player));
}

/**
 * @brief The command setrep: sets how much a faction likes a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param repGroup The faction.
 * @param value From -1 (hostile) to 1 (friendly).
 */
static void SetRep(CCmds* admin, const CharacterName& player, const Nickname<GameList::Factions>& repGroup, float value)
{
	admin->Answer(Hk::Player::SetRep(player, repGroup, value));
}

/**
 * @brief The command getrep: shows how much a faction likes a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param repGroup The faction.
 */
static void GetRep(CCmds* admin, const CharacterName& player, const Nickname<GameList::Factions>& repGroup)
{
	const auto rep = Hk::Player::GetRep(player, repGroup);
	if (admin->HasFailed(rep))
		return;

	admin->Print(std::format("feelings={}", rep.value()), std::format("{} likes {}: {}", wstos(repGroup), wstos(player), rep.value()));
	admin->Ok();
}

/**
 * @brief The command enumcargo: lists the cargo of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void EnumCargo(CCmds* admin, const CharacterName& player)
{
	int holdSize = 0;
	const auto cargo = Hk::Player::EnumCargo(player, holdSize);
	if (admin->HasFailed(cargo))
		return;

	admin->Print(std::format("remainingholdsize={}", holdSize), std::format("There is room for {} more.", holdSize));
	for (const auto& item : cargo.value())
	{
		if (item.bMounted)
			continue;

		const auto* good = GoodList::find_by_id(item.iArchId);
		admin->Print(std::format("id={} archid={} count={} mission={}", item.iId, item.iArchId, item.iCount, item.bMission ? 1 : 0),
		    std::format("ID {}: {} x {}{}",
		        item.iId,
		        item.iCount,
		        good ? wstos(Hk::Message::GetWStringFromIdS(good->iIdSName)) : std::to_string(item.iArchId),
		        item.bMission ? " (for a mission)" : ""));
	}

	admin->Ok();
}

/**
 * @brief The command addcargo: puts something in the cargo hold of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param good The good.
 * @param count How many.
 * @param mission 1 if it belongs to a mission, so that it can't be sold.
 */
static void AddCargo(CCmds* admin, const CharacterName& player, const Nickname<GameList::Goods>& good, uint count, std::optional<uint> mission)
{
	admin->Answer(Hk::Player::AddCargo(player, good, static_cast<int>(count), mission.value_or(0) != 0));
}

/**
 * @brief The command removecargo: takes something from the cargo hold of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param id The number that enumcargo shows.
 * @param count How many.
 */
static void RemoveCargo(CCmds* admin, const CharacterName& player, uint id, uint count)
{
	admin->Answer(Hk::Player::RemoveCargo(player, static_cast<ushort>(id), static_cast<int>(count)));
}

/**
 * @brief The command rename: gives a character another name.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param newName The new name.
 */
static void Rename(CCmds* admin, const CharacterName& player, const std::wstring& newName)
{
	admin->Answer(Hk::Player::Rename(player, newName, false));
}

/**
 * @brief The command deletechar: deletes a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void DeleteChar(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::Rename(player, L"", true));
}

/**
 * @brief The command readcharfile: shows the file of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void ReadCharFile(CCmds* admin, const CharacterName& player)
{
	const auto lines = Hk::Player::ReadCharFile(player);
	if (admin->HasFailed(lines))
		return;

	for (const auto& line : lines.value())
		admin->Print(wstos(line));

	admin->Ok();
}

/**
 * @brief The command writecharfile: replaces the file of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param data The new content.
 */
static void WriteCharFile(CCmds* admin, const CharacterName& player, const Text& data)
{
	admin->Answer(Hk::Player::WriteCharFile(player, data));
}

/**
 * @brief The command getaccountdirname: shows in which folder the files of an account are.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetAccountDirName(CCmds* admin, const CharacterName& player)
{
	const auto account = Hk::Client::GetAccountByCharName(player);
	if (admin->HasFailed(account))
		return;

	const auto folder = wstos(Hk::Client::GetAccountDirName(account.value()));
	admin->Print(std::format("dirname={}\nOK", folder), std::format("The folder of the account is {}.", folder));
}

/**
 * @brief The command getcharfilename: shows the name of the file of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetCharFileName(CCmds* admin, const CharacterName& player)
{
	if (const auto fileName = Hk::Client::GetCharFileName(player); !admin->HasFailed(fileName))
		admin->Print(std::format("filename={}", wstos(fileName.value())), std::format("The file of {} is {}.fl.", wstos(player), wstos(fileName.value())));
}

/**
 * @brief The command savechar: saves a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void SaveChar(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::SaveChar(player));
}

/**
 * @brief The command getreservedslot: shows whether a player can join when the server is almost full.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetReservedSlot(CCmds* admin, const CharacterName& player)
{
	const auto reservedSlot = Hk::Player::GetReservedSlot(player);
	if (admin->HasFailed(reservedSlot))
		return;

	admin->Print(std::format("reservedslot={}\nOK\n", reservedSlot.value() ? "yes" : "no"),
	    std::format("{} {} a reserved slot.", wstos(player), reservedSlot.value() ? "has" : "does not have"));
	admin->Ok();
}

/**
 * @brief The command setreservedslot: decides whether a player can join when the server is almost full.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param value 1 for a reserved slot, and 0 for none.
 */
static void SetReservedSlot(CCmds* admin, const CharacterName& player, uint value)
{
	admin->Answer(Hk::Player::SetReservedSlot(player, value != 0));
}

std::vector<Command> AdminCommands::Characters()
{
	return {
	    AdminCommand(RIGHT_CASH, L"getcash", L"<player>", GetCash, L"Shows how many credits a character has."),
	    AdminCommand(RIGHT_CASH, L"setcash", L"<player> <amount>", SetCash, L"Sets how many credits a character has."),
	    AdminCommand(RIGHT_CASH, L"addcash", L"<player> <amount>", AddCash, L"Gives credits to a character."),
	    CannotBeUndone(AdminCommand(RIGHT_REPUTATION, L"resetrep", L"<player>", ResetRep, L"Sets the reputation of a character back to that of a new one.")),
	    AdminCommand(RIGHT_REPUTATION,
	        L"setrep",
	        L"<player> <faction> <value>",
	        SetRep,
	        L"Sets how much a faction likes a character, from -1 (hostile) to 1 (friendly)."),
	    AdminCommand(
	        RIGHT_REPUTATION, L"getrep", L"<player> <faction>", GetRep, L"Shows how much a faction likes a character, from -1 (hostile) to 1 (friendly)."),
	    AdminCommand(RIGHT_CARGO, L"enumcargo", L"<player>", EnumCargo, L"Lists the cargo of a character, with the IDs that removecargo needs."),
	    AdminCommand(RIGHT_CARGO,
	        L"addcargo",
	        L"<player> <good> <count> [mission]",
	        AddCargo,
	        L"Puts goods or equipment into the cargo hold of a character. With 1 as the last value, it is cargo of a mission."),
	    AdminCommand(RIGHT_CARGO,
	        L"removecargo",
	        L"<player> <id> <count>",
	        RemoveCargo,
	        L"Removes something from the cargo hold of a character. enumcargo shows the IDs."),
	    AdminCommand(RIGHT_CHARACTERS, L"rename", L"<player> <new name>", Rename, L"Gives a character a new name. The player is kicked if they are online."),
	    CannotBeUndone(AdminCommand(RIGHT_CHARACTERS, L"deletechar", L"<player>", DeleteChar, L"Deletes a character.")),
	    AdminCommand(RIGHT_CHARACTERS, L"readcharfile", L"<player>", ReadCharFile, L"Shows the file of a character."),
	    CannotBeUndone(AdminCommand(RIGHT_CHARACTERS, L"writecharfile", L"<player> <data>", WriteCharFile, L"Replaces the file of a character.")),
	    AdminCommand(RIGHT_OTHER, L"getaccountdirname", L"<player>", GetAccountDirName, L"Shows the folder of the account of a character."),
	    AdminCommand(RIGHT_OTHER, L"getcharfilename", L"<player>", GetCharFileName, L"Shows the name of the file of a character."),
	    AdminCommand(RIGHT_OTHER, L"savechar", L"<player>", SaveChar, L"Saves a character now."),
	    AdminCommand(RIGHT_SETTINGS, L"getreservedslot", L"<player>", GetReservedSlot, L"Shows whether a character can join even if the server is full."),
	    AdminCommand(RIGHT_SETTINGS,
	        L"setreservedslot",
	        L"<player> <value>",
	        SetReservedSlot,
	        L"Decides whether a character can join even if the server is full: 1 for yes, 0 for no."),
	};
}
