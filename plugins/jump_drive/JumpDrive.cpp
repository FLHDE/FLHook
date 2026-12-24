#include "JumpDrive.h"

namespace Plugins::JumpDrive
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->blockedSystems = CreateIDs(global->config.blockedSystems);
	}

	/**
	 * @brief Finds the jump drive of a ship.
	 * @param client The player.
	 * @return The drive, or null if the ship has none.
	 */
	static const Drive* FindDrive(ClientId client)
	{
		const auto& drives = global->config.drives;
		const auto drive = std::ranges::find_if(drives, [client](const auto& item) { return Hk::Player::HasMounted(client, CreateID(item.first.c_str())); });
		return drive == drives.end() ? nullptr : &drive->second;
	}

	/**
	 * @brief Checks whether something is a jump gate or a jump hole.
	 * @param object The object in space.
	 * @return True if that is the case.
	 */
	static bool IsJump(uint object)
	{
		const auto type = Hk::Solar::GetType(object);
		return type.has_value() && type.value() & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE);
	}

	/**
	 * @brief Finds the place next to an object where a ship arrives, on the side from which it comes.
	 * @param object The object in space.
	 * @param from Where the ship is now.
	 * @return The place.
	 */
	static Vector GetArrival(uint object, const Vector& from)
	{
		constexpr float DISTANCE = 1000;

		const Vector to = Hk::Solar::GetLocation(object, IdType::Solar).value().first;
		float radius = 0;
		Vector center {};
		pub::SpaceObj::GetRadius(object, radius, center);

		const float distance = Hk::Math::Distance3D(from, to);
		const float share = distance > 0 ? std::min((radius + DISTANCE) / distance, 1.0f) : 0;
		return {to.x + (from.x - to.x) * share, to.y + (from.y - to.y) * share, to.z + (from.z - to.z) * share};
	}

	/**
	 * @brief Finds out why a ship can't jump now. This is checked before and after charging.
	 * @param client The player.
	 * @param jump What the player wants to do.
	 * @return The reason, or an empty text if it can.
	 */
	static std::wstring FindProblem(ClientId client, const Jump& jump)
	{
		const auto system = Hk::Player::GetSystem(client);
		if (system.has_error() || std::ranges::find(global->blockedSystems, system.value()) != global->blockedSystems.end())
			return L"Jump drives don't work in this system.";
		if (ClientInfo[client].bTradelane)
			return L"You can't jump out of a trade lane.";

		float health = 0;
		float maximum = 0;
		if (pub::SpaceObj::GetHealth(jump.ship, health, maximum) != 0 || health * 100 < maximum * global->config.minimumHull)
			return L"Your ship is too damaged to jump.";
		if (!jump.drive.fuel.empty() && Hk::Player::CountCargo(client, CreateID(jump.drive.fuel.c_str())) < jump.drive.fuelAmount)
			return std::format(L"You need {} {} to jump.", jump.drive.fuelAmount, Hk::Message::GetItemName(CreateID(jump.drive.fuel.c_str())));

		if (jump.target)
		{
			if (Hk::Solar::GetSystemBySpaceId(jump.target) != system)
				return L"Your target is gone.";
			if (IsJump(jump.target) && !jump.drive.usesGates)
				return L"Your jump drive can't use jump gates and jump holes.";
		}

		const Vector from = Hk::Solar::GetLocation(jump.ship, IdType::Ship).value().first;
		const Vector to = jump.target ? Hk::Solar::GetLocation(jump.target, IdType::Solar).value().first : jump.position;
		if (jump.drive.range > 0 && Hk::Math::Distance3D(from, to) > jump.drive.range)
			return std::format(L"This is too far away. The range of your jump drive is {:.0f}K.", jump.drive.range / 1000);
		return L"";
	}

	/**
	 * @brief Switches the drive off.
	 * @param client The player.
	 * @param reason What the player is told.
	 */
	static void Stop(ClientId client, const std::wstring& reason)
	{
		global->jumps[client] = {};
		PrintUserCmdText(client, reason);
	}

	/**
	 * @brief Starts to charge the drive, or tells the player why this is not possible.
	 * @param client The player.
	 * @param jump What the player wants to do.
	 */
	static void Start(ClientId client, Jump jump)
	{
		if (const auto problem = FindProblem(client, jump); !problem.empty())
		{
			PrintUserCmdText(client, problem);
			return;
		}

		jump.time = Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(jump.drive.chargeTime) * 1000;
		PrintUserCmdText(client, std::format(L"Your jump drive needs {} seconds to charge. Type /jump to stop it.", jump.drive.chargeTime));
		global->jumps[client] = std::move(jump);

		if (const auto& message = global->config.chargingMessage; !message.empty())
			PrintLocalUserCmdText(client, ReplaceStr(message, L"%player", Hk::Client::GetCharacterNameByID(client).value()), 15000);
	}

	/**
	 * @brief The command /jump: without a position, the ship jumps to its target. If the drive is charging, it is switched off.
	 * @param client The player.
	 * @param x The first number of the position.
	 * @param y The second number of the position.
	 * @param z The third number of the position.
	 */
	void UserCmdJump(ClientId client, std::optional<float> x, std::optional<float> y, std::optional<float> z)
	{
		if (global->jumps[client].ship)
		{
			Stop(client, L"The jump drive is off.");
			return;
		}

		const auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
		{
			PrintUserCmdText(client, L"You have to be in space to jump.");
			return;
		}

		const Drive* drive = FindDrive(client);
		if (!drive)
		{
			PrintUserCmdText(client, L"Your ship has no jump drive.");
			return;
		}

		if (const auto now = Hk::Time::GetUnixMiliseconds(); now < global->cooldowns[client])
		{
			PrintUserCmdText(client, std::format(L"Your jump drive is ready again in {} seconds.", (global->cooldowns[client] - now + 999) / 1000));
			return;
		}

		Jump jump;
		jump.ship = ship.value();
		jump.drive = *drive;
		if (x)
		{
			// The server kicks players who are farther away
			constexpr float LIMIT = 1e6f;
			if (!z)
			{
				PrintUserCmdText(client, L"A position needs three numbers, for example /jump 10000 0 -25000");
				return;
			}
			if (!(std::abs(*x) < LIMIT && std::abs(*y) < LIMIT && std::abs(*z) < LIMIT))
			{
				PrintUserCmdText(client, L"This position is outside of the system.");
				return;
			}
			jump.position = {*x, *y, *z};
		}
		else
		{
			const auto target = Hk::Player::GetTarget(client);
			if (target.has_error())
			{
				PrintUserCmdText(client, L"Select a target, or type the position, for example /jump 10000 0 -25000");
				return;
			}
			jump.target = target.value();
		}
		Start(client, std::move(jump));
	}

	/**
	 * @brief Does what the player has been waiting for.
	 * @param client The player.
	 */
	static void Finish(ClientId client)
	{
		const Jump jump = std::exchange(global->jumps[client], {});
		if (const auto problem = FindProblem(client, jump); !problem.empty())
		{
			PrintUserCmdText(client, problem);
			return;
		}

		if (jump.target && IsJump(jump.target))
		{
			if (Hk::Player::InstantDock(client, jump.target).has_error())
			{
				PrintUserCmdText(client, L"You can't jump there.");
				return;
			}
		}
		else
		{
			const auto [position, rotation] = Hk::Solar::GetLocation(jump.ship, IdType::Ship).value();
			Hk::Player::RelocateClient(client, jump.target ? GetArrival(jump.target, position) : jump.position, rotation);
		}

		if (!jump.drive.fuel.empty())
			Hk::Player::TakeCargo(client, CreateID(jump.drive.fuel.c_str()), jump.drive.fuelAmount);
		global->cooldowns[client] = Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(jump.drive.cooldown) * 1000;
	}

	/** @brief Lets the ships jump whose drives are ready. Is called once per second. */
	void CheckJumps()
	{
		const auto now = Hk::Time::GetUnixMiliseconds();
		for (uint client = 1; client <= MaxClientId; client++)
		{
			if (auto& cooldown = global->cooldowns[client]; cooldown && now >= cooldown)
			{
				cooldown = 0;
				PrintUserCmdText(client, L"Your jump drive is ready again.");
			}

			const auto& jump = global->jumps[client];
			if (!jump.ship)
				continue;

			// They have docked, died or left
			if (const auto ship = Hk::Player::GetShip(client); ship.has_error() || ship.value() != jump.ship)
				global->jumps[client] = {};
			else if (now >= jump.time)
				Finish(client);
		}
	}

	const std::vector<Timer> timers = {{CheckJumps, 1}};

	/**
	 * @brief Called when a missile hits something. Cruise disruptors stop a drive that is charging.
	 * @param inspect What was hit.
	 * @param missile The missile.
	 * @param damageList The damage.
	 * @return Always 0, which lets the server go on.
	 */
	int GuidedHit(char*& inspect, [[maybe_unused]] char*& missile, DamageList*& damageList)
	{
		const auto cause = damageList->get_cause();
		if (!global->config.disruptorsStopCharging || (cause != DamageCause::CruiseDisrupter && cause != DamageCause::UnkDisrupter))
			return 0;

		// The game has the client ID of the ship here. It is 0 for NPCs.
		const char* target = nullptr;
		uint client = 0;
		memcpy(&target, inspect + 0x10, 4);
		memcpy(&client, target + 0xB4, 4);
		if (client && client <= MaxClientId && global->jumps[client].ship)
			Stop(client, L"Your jump drive was disrupted.");
		return 0;
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->jumps[client] = {};
		global->cooldowns[client] = 0;
	}

	const std::vector commands = {
	    PlayerCommand(L"/jump", L"[x] [y] [z]", UserCmdJump,
	        L"Jumps to your target, or to a position in this system. If your target is a jump gate or a jump hole, you go through it."),
	};
} // namespace Plugins::JumpDrive

using namespace Plugins::JumpDrive;

REFL_AUTO(type(Drive), field(fuel, AttrPick(GameList::Goods), AttrHelp("What is needed for each jump. If this is empty, the drive needs no fuel.")),
    field(fuelAmount, AttrMin {0}, AttrHelp("How much fuel each jump needs.")),
    field(chargeTime, AttrHelp("How long the drive needs before the ship jumps, in seconds.")),
    field(cooldown, AttrHelp("How long it takes after a jump until the next one is possible, in seconds.")),
    field(range, AttrMin {0.0f}, AttrHelp("How far a ship can jump, in metres. 0 is for any distance.")),
    field(usesGates, AttrName("Can use gates"), AttrHelp("Lets ships go through jump gates and jump holes from far away, if these are in range.")));
REFL_AUTO(type(Config), field(drives, AttrPick(GameList::Equipment), AttrColumns("Item"), AttrHelp("Ships can jump if one of these items is mounted on them.")),
    field(blockedSystems, AttrPick(GameList::Systems), AttrHelp("Jump drives don't work in these systems.")),
    field(minimumHull, AttrMin {0.0f}, AttrMax {100.0f}, AttrHelp("How much of the hull must be left to jump, in percent.")),
    field(disruptorsStopCharging, AttrHelp("A cruise disruptor that hits the ship stops the drive while it is charging.")),
    field(chargingMessage, AttrHelp("What players within 15K are told. %player is replaced. If this is empty, they are told nothing.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Jump Drive");
	pi->shortName("jump_drive");
	pi->description("Ships with a jump drive can jump to another place in the system, or through a jump gate or a jump hole that is far away. The drive is an "
	                "item that you choose. It needs time to charge, and fuel.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__GuidedHit, &GuidedHit);
}
