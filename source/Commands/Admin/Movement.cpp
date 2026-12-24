#include "Commands/Commands.hpp"

/** Beam a player to a base. Works across systems but needs improvement of the path selection algorithm */
static void Beam(CCmds* admin, const CharacterName& player, const BaseName& baseName)
{
	try
	{
		const auto base = Hk::Solar::GetBaseByWildcard(baseName);
		if (admin->HasFailed(base) || admin->HasFailed(Hk::Player::Beam(player, base.value()->baseId)))
			return;

		const auto moved = std::format("Moved to {}", wstos(Hk::Message::GetWStringFromIdS(base.value()->baseIdS)));
		admin->Print(moved + "\nOK", moved + ".");
	}
	catch (...)
	{ // exception, kick player
		Hk::Player::Kick(player);
		admin->Fail("This did not work, so the player was kicked.");
	}
}

/** Chase a player. Only works in system as you'd need a client hook to do across system */
static void Chase(CCmds* admin, const CharacterName& player)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (admin->HasFailed(adminInfo))
		return;

	const auto target = Hk::Admin::GetPlayerInfo(player, false);
	if (target.has_error() || target.value().ship == 0)
	{
		admin->Fail("The player is not in space.");
		return;
	}

	if (target.value().iSystem != adminInfo.value().iSystem)
	{
		admin->Fail("The player has to be in the same system as you.");
		return;
	}

	Vector pos {};
	Matrix ornt {};
	pub::SpaceObj::GetLocation(target.value().ship, pos, ornt);
	pos.y += 100;

	Hk::Player::RelocateClient(adminInfo.value().client, pos, ornt);
}

/** Pull a player to you. Only works in system as you'd need a client hook to move their system **/
static void Pull(CCmds* admin, const CharacterName& player)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (admin->HasFailed(adminInfo))
		return;

	if (adminInfo.value().ship == 0)
	{
		admin->Fail("You have to be in space.");
		return;
	}

	const auto target = Hk::Admin::GetPlayerInfo(player, false);
	if (target.has_error() || target.value().ship == 0)
	{
		admin->Fail("The player is not in space.");
		return;
	}

	if (target.value().iSystem != adminInfo.value().iSystem)
	{
		admin->Fail("The player has to be in the same system as you.");
		return;
	}

	Vector pos {};
	Matrix ornt {};
	pub::SpaceObj::GetLocation(adminInfo.value().ship, pos, ornt);
	pos.y += 400;

	Hk::Player::RelocateClient(target.value().client, pos, ornt);
	admin->Ok();
}

/** Move to location */
static void Move(CCmds* admin, float x, float y, float z)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (admin->HasFailed(adminInfo))
		return;

	Vector pos {};
	Matrix rot {};
	pub::SpaceObj::GetLocation(adminInfo.value().ship, pos, rot);
	pos.x = x;
	pos.y = y;
	pos.z = z;
	admin->Print(std::format("Moving to {:.2f} {:.2f} {:.2f}", pos.x, pos.y, pos.z));
	Hk::Player::RelocateClient(adminInfo.value().client, pos, rot);
}

std::vector<Command> AdminCommands::Movement()
{
	return {
	    AdminCommand(RIGHT_BEAMKILL, L"beam", L"<player> <base>", Beam, L"Moves a player to a base."),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"chase", L"<player>", Chase, L"Moves you to a player in the same system.")),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"pull", L"<player>", Pull, L"Moves a player in the same system to you.")),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"move", L"<x> <y> <z>", Move, L"Moves you to another place in the same system.")),
	};
}
