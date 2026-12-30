#include "Commands/Commands.hpp"

/**
 * @brief The command kick: disconnects a player from the server.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param reason What the player is told, if anything.
 */
static void Kick(CCmds* admin, const CharacterName& player, const std::optional<Text>& reason)
{
	admin->Answer(Hk::Player::KickReason(player, reason.value_or(Text {})), std::format("Kicked {}.", ToNarrow(player)));
}

/**
 * @brief The command ban: bans the account of a character, and kicks the player.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void Ban(CCmds* admin, const CharacterName& player)
{
	if (admin->HasFailed(Hk::Player::Ban(player, true)))
		return;

	(void)Hk::Player::KickReason(player, L"Player banned"); // this fails if the player is offline
	admin->Print("OK", std::format("Banned {}.", ToNarrow(player)));
}

/**
 * @brief The command tempban: bans the account of a character for some minutes, and kicks the player.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param minutes For how many minutes.
 */
static void TempBan(CCmds* admin, const CharacterName& player, uint minutes)
{
	if (!FLHookConfig::Get()->general.tempBansEnabled)
	{
		admin->Print("TempBan disabled", "Bans for some minutes are switched off in the settings.");
		return;
	}

	if (admin->HasFailed(Hk::Player::TempBan(player, minutes)))
		return;

	(void)Hk::Player::KickReason(player, L"Player tempbanned"); // this fails if the player is offline
	admin->Print("OK", std::format("Banned {} for {} minutes.", ToNarrow(player), minutes));
}

/**
 * @brief The command unban: lifts the ban of an account.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void Unban(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::Ban(player, false), std::format("Lifted the ban of {}.", ToNarrow(player)));
}

/**
 * @brief The command kill: destroys the ship of a player.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void Kill(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Player::Kill(player), std::format("Destroyed the ship of {}.", ToNarrow(player)));
}

/**
 * @brief The command getadmin: shows the rights of an admin.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetAdmin(CCmds* admin, const CharacterName& player)
{
	if (const auto rights = Hk::Admin::GetAdmin(player); !admin->HasFailed(rights))
		admin->Print(
		    std::format("rights={}\nOK\n", ToNarrow(rights.value())), std::format("{} has the rights {}.", ToNarrow(player), ToNarrow(rights.value())));
}

/**
 * @brief The command setadmin: makes a player an admin.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param rights The names of the rights, separated by commas.
 */
static void SetAdmin(CCmds* admin, const CharacterName& player, const Rights& rights)
{
	admin->Answer(Hk::Admin::SetAdmin(player, rights), std::format("Made {} an admin with the rights {}.", ToNarrow(player), ToNarrow(rights)));
}

/**
 * @brief The command deladmin: takes all rights from an admin.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void DelAdmin(CCmds* admin, const CharacterName& player)
{
	admin->Answer(Hk::Admin::DelAdmin(player), std::format("Took all rights from {}.", ToNarrow(player)));
}

/** @brief The commands to kick, ban and kill players, and to make them admins. */
std::vector<Command> AdminCommands::Moderation()
{
	return {
	    AdminCommand(RIGHT_KICKBAN, L"kick", L"<player> [reason]", Kick, L"Disconnects a player from the server."),
	    CannotBeUndone(AdminCommand(RIGHT_KICKBAN, {L"ban", L"kickban"}, L"<player>", Ban, L"Bans the account of a character, and kicks the player.")),
	    AdminCommand(RIGHT_KICKBAN, L"tempban", L"<player> <minutes>", TempBan, L"Bans the account of a character for some minutes, and kicks the player."),
	    AdminCommand(RIGHT_KICKBAN, L"unban", L"<player>", Unban, L"Lifts the ban of an account."),
	    CannotBeUndone(AdminCommand(RIGHT_BEAMKILL, L"kill", L"<player>", Kill, L"Destroys the ship of a player.")),
	    AdminCommand(RIGHT_SUPERADMIN, L"getadmin", L"<player>", GetAdmin, L"Shows the rights of an admin."),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN,
	        L"setadmin",
	        L"<player> <rights>",
	        SetAdmin,
	        L"Makes a player an admin with these rights, separated by commas, for example superadmin or cash,kickban.")),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"deladmin", L"<player>", DelAdmin, L"Takes all rights from an admin.")),
	};
}
