#include "Commands/Commands.hpp"
#include "Features/CharacterEditor.hpp"
#include "Helpers/Player/Player.hpp"

/**
 * @brief Finds what players call a good.
 * @param goodId The ID of the good.
 * @return The name, or the ID if there is no such good.
 */
static std::string GetGoodName(uint goodId)
{
	const auto* good = GoodList::find_by_id(goodId);
	return good ? ToNarrow(Hk::Message::GetWStringFromIdS(good->iIdSName)) : std::to_string(goodId);
}

/**
 * @brief The command getcash: shows how many credits a character has.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetCash(CCmds* admin, const CharacterName& player)
{
	if (const auto cash = Hk::Player::GetCash(player); !admin->HasFailed(cash))
		admin->Print(std::format("cash={}\nOK\n", cash.value()), std::format("{} has {} credits.", ToNarrow(player), ToNarrow(ToMoneyStr(cash.value()))));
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
	if (admin->HasFailed(Hk::Player::AddCash(player, amount)))
		return;

	if (!admin->IsProgram())
		admin->Print(std::format("Gave {} credits to {}.", ToNarrow(ToMoneyStr(amount.value)), ToNarrow(player)));
	GetCash(admin, player);
}

/**
 * @brief The command resetrep: sets the reputation of a character back to that of a new one.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void ResetRep(CCmds* admin, const CharacterName& player)
{
	const auto resetOffline = [](CharacterDetails& details) -> cpp::result<void, Error> {
		const auto reputation = CharacterEditor::GetFirstReputation();
		if (reputation.empty())
			return cpp::fail(Error::MpNewCharacterFileNotFoundOrInvalid);
		for (const auto& [faction, value] : reputation)
			details.reputation[faction] = value;
		return {};
	};
	admin->Answer(CharacterEditor::IsOnline(player) ? Hk::Player::ResetRep(player) : CharacterEditor::Change(player, resetOffline),
	    std::format("Set the reputation of {} back to that of a new character.", ToNarrow(player)));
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
	const auto setOffline = [&](CharacterDetails& details) -> cpp::result<void, Error> {
		uint faction = 0;
		pub::Reputation::GetReputationGroup(faction, ToNarrow(repGroup).c_str());
		if (faction == UINT_MAX)
			return cpp::fail(Error::InvalidRepGroup);
		details.reputation[ToLower(ToNarrow(repGroup))] = value;
		return {};
	};
	admin->Answer(CharacterEditor::IsOnline(player) ? Hk::Player::SetRep(player, repGroup, value) : CharacterEditor::Change(player, setOffline),
	    std::format("Set the reputation of {} with {} to {}.", ToNarrow(player), ToNarrow(Hk::Message::GetFactionName(repGroup)), value));
}

/**
 * @brief The command getrep: shows how much a faction likes a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param repGroup The faction.
 */
static void GetRep(CCmds* admin, const CharacterName& player, const Nickname<GameList::Factions>& repGroup)
{
	const auto getOffline = [&]() -> cpp::result<float, Error> {
		const auto details = CharacterEditor::Read(player);
		if (details.has_error())
			return cpp::fail(details.error());
		const auto& reputations = details.value().reputation;
		const auto found = reputations.find(ToLower(ToNarrow(repGroup)));
		if (found == reputations.end())
			return cpp::fail(Error::InvalidRepGroup);
		return found->second;
	};
	const auto reputation = CharacterEditor::IsOnline(player) ? Hk::Player::GetRep(player, repGroup) : getOffline();
	if (admin->HasFailed(reputation))
		return;

	admin->Print(std::format("feelings={}", reputation.value()),
	    std::format("The reputation of {} with {} is {}.", ToNarrow(player), ToNarrow(Hk::Message::GetFactionName(repGroup)), reputation.value()));
	admin->Ok();
}

/**
 * @brief Finds the cargo of a character.
 * @param player The name of the character.
 * @param holdSize Receives how much room is left.
 * @return The cargo, or an error. If the character is offline, the IDs are only the places in the file.
 */
static cpp::result<const std::list<CargoInfo>, Error> GetCargo(const CharacterName& player, int& holdSize)
{
	if (CharacterEditor::IsOnline(player))
		return Hk::Player::EnumCargo(player, holdSize);

	const auto details = CharacterEditor::Read(player);
	if (details.has_error())
		return cpp::fail(details.error());

	std::list<CargoInfo> cargo;
	for (const auto& item : details.value().cargo)
		cargo.push_back({static_cast<uint>(cargo.size() + 1), static_cast<int>(item.count), item.archetype, item.health, item.isMission, false});
	const auto* ship = Archetype::GetShip(details.value().ship);
	holdSize = static_cast<int>((ship ? ship->fHoldSize : 0) - ShipEquipment::GetVolume(details.value().cargo));
	return cargo;
}

/**
 * @brief The command enumcargo: lists the cargo of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void EnumCargo(CCmds* admin, const CharacterName& player)
{
	int holdSize = 0;
	const auto cargo = GetCargo(player, holdSize);
	if (admin->HasFailed(cargo))
		return;

	admin->Print(std::format("remainingholdsize={}", holdSize), std::format("There is room for {} more.", holdSize));
	for (const auto& item : cargo.value())
	{
		if (item.isMounted)
			continue;

		admin->Print(std::format("id={} archid={} count={} mission={}", item.id, item.archId, item.count, item.isMission ? 1 : 0),
		    std::format("ID {}: {} x {}{}", item.id, item.count, GetGoodName(item.archId), item.isMission ? " (for a mission)" : ""));
	}

	admin->Ok();
}

constexpr uint MAX_SINGLE_ITEMS = 1000; // Things like weapons need no room, but each of them is a line in the file

/**
 * @brief The command addcargo: puts something in the cargo hold of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param goodName The nickname or the ID of the good.
 * @param count How many.
 * @param mission 1 if it belongs to a mission, so that it can't be sold.
 */
static void AddCargo(CCmds* admin, const CharacterName& player, const Nickname<GameList::Goods>& goodName, uint count, std::optional<uint> mission)
{
	uint goodId = ToInt(goodName);
	if (!goodId)
		pub::GetGoodID(goodId, ToNarrow(goodName).c_str());
	const bool isMission = mission.value_or(0) != 0;
	const auto addOffline = [&](CharacterDetails& details) -> cpp::result<void, Error> {
		const auto* good = GoodList::find_by_id(goodId);
		const auto* equipment = good ? Archetype::GetEquipment(good->iArchId) : nullptr;
		if (!equipment)
			return cpp::fail(Error::InvalidGood);
		const CargoType type {good->iArchId, equipment->fVolume, Hk::Player::IsCombinable(good)};
		if (!type.isCombinable && count > MAX_SINGLE_ITEMS)
			return cpp::fail(Error::NotEnoughRoom);
		ShipEquipment::AddCargo(details.cargo, type, count, isMission);
		return {};
	};
	admin->Answer(CharacterEditor::IsOnline(player) ? Hk::Player::AddCargo(player, goodId, static_cast<int>(count), isMission)
	                                                : CharacterEditor::Change(player, addOffline),
	    std::format("Added {} x {} to the cargo of {}.", count, GetGoodName(goodId), ToNarrow(player)));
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
	int holdSize = 0;
	const auto cargo = GetCargo(player, holdSize);
	if (admin->HasFailed(cargo))
		return;

	const auto item = std::ranges::find(cargo.value(), id, &CargoInfo::id);
	if (item == cargo.value().end())
	{
		if (admin->IsProgram())
			admin->Ok(); // it is gone, which is what they want
		else
			admin->Fail(std::format("{} has no cargo with the ID {}. enumcargo shows the IDs.", ToNarrow(player), id));
		return;
	}

	const uint removed = std::min(count, static_cast<uint>(item->count)); // there are no more than that
	const auto name = GetGoodName(item->archId);
	const auto removeOffline = [&](CharacterDetails& details) -> cpp::result<void, Error> {
		const auto existing = details.cargo.begin() + id - 1;
		existing->count -= removed;
		if (existing->count == 0)
			details.cargo.erase(existing);
		return {};
	};
	admin->Answer(CharacterEditor::IsOnline(player) ? Hk::Player::RemoveCargo(player, static_cast<ushort>(id), static_cast<int>(removed))
	                                                : CharacterEditor::Change(player, removeOffline),
	    std::format("Removed {} x {} from the cargo of {}.", removed, name, ToNarrow(player)));
}

/**
 * @brief The command rename: gives a character another name.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param newName The new name.
 */
static void Rename(CCmds* admin, const CharacterName& player, const std::wstring& newName)
{
	admin->Answer(Hk::Player::Rename(player, newName, false), std::format("Renamed {} to {}.", ToNarrow(player), ToNarrow(newName)));
}

/** @brief Which characters of an account are moved. */
enum class MovedCharacters
{
	One,
	All,
};

/**
 * @brief The command movechar: moves a character to another account, for example because a player can't log in to the old one any more.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param target Another character, who is on the new account.
 * @param which Whether all other characters on the old account are moved as well.
 */
static void MoveChar(CCmds* admin, const CharacterName& player, const CharacterName& target, std::optional<MovedCharacters> which)
{
	const auto oldAccount = Hk::Client::GetAccountByCharName(player);
	const auto newAccount = Hk::Client::GetAccountByCharName(target);
	if (admin->HasFailed(oldAccount) || admin->HasFailed(newAccount))
		return;

	std::vector<std::wstring> characters = {player};
	if (which == MovedCharacters::All)
		characters = Hk::Player::GetCharacters(oldAccount.value());

	// Checked before the first one is moved, so that nobody ends up with half of them
	const bool isSameAccount = oldAccount.value() == newAccount.value();
	if (isSameAccount || !Hk::Player::HasRoomFor(newAccount.value(), characters.size()))
	{
		admin->PrintError(isSameAccount ? Error::SameAccount : Error::AccountIsFull);
		return;
	}

	for (const auto& character : characters)
	{
		if (admin->HasFailed(Hk::Player::MoveToAccount(character, newAccount.value())))
			return;
		admin->Print(std::format("Moved {} to the account of {}.", ToNarrow(character), ToNarrow(target)));
	}
	admin->Ok();
}

/**
 * @brief The command deletechar: deletes a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void DeleteChar(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::Rename(player, L"", true), std::format("Deleted {}.", ToNarrow(player)));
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
		admin->Print(ToNarrow(line));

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
	admin->Answer(Hk::Player::WriteCharFile(player, data), std::format("Replaced the file of {}.", ToNarrow(player)));
}

/**
 * @brief The command restorechar: undoes the last change of an admin to the file of a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void RestoreChar(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::RestoreCharFile(player),
	    std::format("{} is as before the last change. To get back what is lost now, use this command again.", ToNarrow(player)));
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

	const auto folder = ToNarrow(Hk::Client::GetAccountDirName(account.value()));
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
		admin->Print(
		    std::format("filename={}", ToNarrow(fileName.value())), std::format("The file of {} is {}.fl.", ToNarrow(player), ToNarrow(fileName.value())));
}

/**
 * @brief The command savechar: saves a character.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void SaveChar(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::SaveChar(player), std::format("Saved {}.", ToNarrow(player)));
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
	    std::format("{} {} a reserved slot.", ToNarrow(player), reservedSlot.value() ? "has" : "does not have"));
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
	admin->Answer(Hk::Player::SetReservedSlot(player, value != 0),
	    value ? std::format("Reserved a slot for {}.", ToNarrow(player)) : std::format("{} no longer has a reserved slot.", ToNarrow(player)));
}

/** @brief The commands about characters. */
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
	    AdminCommand(RIGHT_CHARACTERS,
	        L"movechar",
	        L"<player> <to account of player> [one/all]",
	        MoveChar,
	        L"Moves a character to the account of another one. With all, all characters of the old account are moved. Whoever is on these accounts is kicked."),
	    CannotBeUndone(AdminCommand(RIGHT_CHARACTERS, L"deletechar", L"<player>", DeleteChar, L"Deletes a character.")),
	    AdminCommand(RIGHT_CHARACTERS, L"readcharfile", L"<player>", ReadCharFile, L"Shows the file of a character."),
	    CannotBeUndone(
	        AdminCommand(RIGHT_CHARACTERS, L"writecharfile", L"<player> <data>", WriteCharFile, L"Replaces the file of a character. The player is kicked.")),
	    CannotBeUndone(AdminCommand(RIGHT_CHARACTERS,
	        L"restorechar",
	        L"<player>",
	        RestoreChar,
	        L"Undoes the last change that an admin has made to a character who was offline. What the player has done since then is lost too.")),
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
