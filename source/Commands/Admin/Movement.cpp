#include "Commands/Commands.hpp"
#include "Features/CharacterEditor.hpp"

/**
 * @brief The command beam: moves a player to a base, also in another system.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param baseName The name or the nickname of the base.
 */
static void Beam(CCmds* admin, const CharacterName& player, const BaseName& baseName)
{
	try
	{
		const auto base = Hk::Solar::GetBaseByWildcard(baseName);
		if (admin->HasFailed(base))
			return;

		const uint baseId = base.value()->baseId;
		const auto beamOffline = [baseId](CharacterDetails& details) -> cpp::result<void, Error> {
			const auto& forbidden = FLHookConfig::GetConst()->general.noBeamBasesHashed;
			if (std::ranges::find(forbidden, baseId) != forbidden.end())
				return cpp::fail(Error::InvalidBaseName);
			details.base = ToNarrow(Hk::Client::GetBaseNickByID(baseId).value_or(L""));
			return {};
		};
		if (admin->HasFailed(CharacterEditor::IsOnline(player) ? Hk::Player::Beam(player, baseId) : CharacterEditor::Change(player, beamOffline)))
			return;

		const auto name = ToNarrow(Hk::Message::GetWStringFromIdS(base.value()->baseIdS));
		admin->Print(std::format("Moved to {}\nOK", name), std::format("Moved {} to {}.", ToNarrow(player), name));
	}
	catch (...)
	{
		Hk::Player::Kick(player);
		admin->Fail(std::format("This did not work, so {} was kicked.", ToNarrow(player)));
	}
}

/**
 * @brief The command chase: moves an admin to a player. Only works in the same system, because another one would need a client hook.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void Chase(CCmds* admin, const CharacterName& player)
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

	if (target.value().systemId != adminInfo.value().systemId)
	{
		admin->Fail("The player has to be in the same system as you.");
		return;
	}

	Vector position {};
	Matrix orientation {};
	pub::SpaceObj::GetLocation(target.value().ship, position, orientation);
	position.y += 100;

	Hk::Player::RelocateClient(adminInfo.value().client, position, orientation);
	admin->Print(std::format("Moved you to {}.", ToNarrow(player)));
}

/**
 * @brief The command pull: moves a player to an admin. Only works in the same system, because another one would need a client hook.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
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

	if (target.value().systemId != adminInfo.value().systemId)
	{
		admin->Fail("The player has to be in the same system as you.");
		return;
	}

	Vector position {};
	Matrix orientation {};
	pub::SpaceObj::GetLocation(adminInfo.value().ship, position, orientation);
	position.y += 400;

	Hk::Player::RelocateClient(target.value().client, position, orientation);
	admin->Print(std::format("Moved {} to you.", ToNarrow(player)));
}

/**
 * @brief The command move: moves an admin to another place in the same system.
 * @param admin Who has typed the command.
 * @param x The new position from left to right on the map.
 * @param y The new position above or below the plane of the map.
 * @param z The new position from top to bottom on the map.
 */
static void Move(CCmds* admin, float x, float y, float z)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (admin->HasFailed(adminInfo))
		return;

	if (adminInfo.value().ship == 0)
	{
		admin->Fail("You have to be in space.");
		return;
	}

	// The server kicks players who are farther away
	constexpr float LIMIT = 1e6f;
	if (!(std::abs(x) < LIMIT && std::abs(y) < LIMIT && std::abs(z) < LIMIT))
	{
		admin->Fail("This position is outside of the system.");
		return;
	}

	Vector position {};
	Matrix orientation {};
	pub::SpaceObj::GetLocation(adminInfo.value().ship, position, orientation);
	position.x = x;
	position.y = y;
	position.z = z;
	Hk::Player::RelocateClient(adminInfo.value().client, position, orientation);
	admin->Print(std::format("Moved you to {:.0f} {:.0f} {:.0f}.", position.x, position.y, position.z));
}

/** @brief The commands to move ships. */
std::vector<Command> AdminCommands::Movement()
{
	return {
	    AdminCommand(RIGHT_BEAMKILL, L"beam", L"<player> <base>", Beam, L"Moves a player to a base."),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"chase", L"<player>", Chase, L"Moves you to a player in the same system.")),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"pull", L"<player>", Pull, L"Moves a player in the same system to you.")),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"move", L"<x> <y> <z>", Move, L"Moves you to another place in the same system.")),
	};
}
