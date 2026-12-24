/**
 * @date Feb, 2010
 * @author Cannon (Ported by Raikkonen 2022)
 * @defgroup MiscCommands Misc Commands
 * @brief
 * The "Misc Commands" plugin provides an array of useful commands that serve as general quality of life features or game enhancements.
 * They are commands that do not really fit into another plugin, or have the significance to belong in FLHook Core.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - togglelights - Activate optional ship lights, these usually default to ones on the docking light hardpoints.
 * - shields - De/Reactivate your shields
 * - pos - Prints the current absolute position of your ship
 * - stuck - Nudges the ship 10m away from where they currently are while stationary. Designed to prevent player capital ships from being wedged.
 * - droprep - Lowers the reputation of the current faction you are affiliated with.
 * - coin - Toss a coin and print the result in local chat.
 * - dice [sides] - Tosses a dice with the specified number of sides, defaulting to 6.
 * - value - Prints the total value of your ship.
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - smiteall [die] - Remove all shields of all players within 15k and plays music.
 * If [die] is specified, then instead of lowering shields, it kills the players.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "coinMessage": "%player tosses %result",
 *     "diceMessage": "%player rolled %number of %max",
 *     "repDropCost": 0,
 *     "smiteMusicId": "music_danger",
 *     "stuckMessage": "Attention! Stand Clear. Towing %player"
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "MiscCommands.h"

namespace Plugins::MiscCommands
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	// Load the configuration
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->smiteMusicHash = CreateID(config.smiteMusicId.c_str());
		global->config = std::make_unique<Config>(config);
	}

	/** Clean up when a client disconnects */
	void ClearClientInfo(ClientId& client)
	{
		global->mapInfo.erase(client);
	}

	/** One second timer */
	void OneSecondTimer()
	{
		// Drop player shields and keep them down.
		for (const auto& [id, info] : global->mapInfo)
		{
			if (auto charName = Hk::Client::GetCharacterNameByID(id); info.shieldsDown && charName.has_value())
			{
				if (const auto playerInfo = Hk::Admin::GetPlayerInfo(charName.value(), false); playerInfo.has_value() && playerInfo.value().ship)
				{
					pub::SpaceObj::DrainShields(playerInfo.value().ship);
				}
			}
		}
	}

	const std::vector<Timer> timers = {{OneSecondTimer, 1}};

	static void SetLights(ClientId client, bool lightsStatus)
	{
		auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
		{
			PrintUserCmdText(client, L"ERR Not in space");
			return;
		}

		bool bLights = false;
		for (st6::list<EquipDesc> const& eqLst = Players[client].equipDescList.equip; const auto& eq : eqLst)
		{
			std::string hp = ToLower(eq.szHardPoint.value);
			if (hp.find("dock") != std::string::npos)
			{
				XActivateEquip ActivateEq;
				ActivateEq.bActivate = lightsStatus;
				ActivateEq.iSpaceId = ship.value();
				ActivateEq.sId = eq.sId;
				Server.ActivateEquip(client, ActivateEq);
				bLights = true;
			}
		}

		if (bLights)
			PrintUserCmdText(client, std::format(L" Lights {}", lightsStatus ? L"on" : L"off"));
		else
			PrintUserCmdText(client, L"Light control not available");
	}

	/** @ingroup MiscCommands
	 * @brief Print the current location of your ship
	 */
	void UserCmdPos(ClientId client)
	{
		const auto playerInfo = Hk::Admin::GetPlayerInfo(client, false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			PrintUserCmdText(client, L"ERR Not in space");
			return;
		}

		auto [pos, rot] = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value();

		Vector erot = Hk::Math::MatrixToEuler(rot);

		wchar_t buf[100];
		_snwprintf_s(buf, sizeof(buf), L"Position %0.0f %0.0f %0.0f Orient %0.0f %0.0f %0.0f", pos.x, pos.y, pos.z, erot.x, erot.y, erot.z);
		PrintUserCmdText(client, buf);
	}

	/** @ingroup MiscCommands
	 * @brief Nudge your ship 15 meters on all axis to try and dislodge a stuck ship.
	 */
	void UserCmdStuck(ClientId client)
	{
		std::wstring wscCharname = ToWChar(Players.GetActiveCharacterName(client));

		const auto playerInfo = Hk::Admin::GetPlayerInfo(client, false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			PrintUserCmdText(client, L"ERR Not in space");
			return;
		}

		auto motion = Hk::Solar::GetMotion(playerInfo.value().ship);
		if (motion.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(motion.error()));
			return;
		}
		const auto& [dir1, dir2] = motion.value();

		if (std::abs(dir1.x) > 5 || std::abs(dir1.y) > 5 || std::abs(dir1.z) > 5)
		{
			PrintUserCmdText(client, L"ERR Ship is moving");
			return;
		}

		auto [pos, rot] = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value();
		pos.x += 15;
		pos.y += 15;
		pos.z += 15;
		Hk::Player::RelocateClient(client, pos, rot);

		std::wstring wscMsg = global->config->stuckMessage;
		wscMsg = ReplaceStr(wscMsg, L"%player", wscCharname);
		PrintLocalUserCmdText(client, wscMsg, 6000.0f);
	}

	/** @ingroup MiscCommands
	 * @brief Command to remove your current affiliation if applicable.
	 */
	void UserCmdDropRep(ClientId client)
	{
		if (!global->config->enableDropRep)
		{
			PrintUserCmdText(client, L"Command Disabled");
			return;
		}

		auto repGroupNick = Hk::Player::GetAffiliation(client);
		if (repGroupNick.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(repGroupNick.error()));
			return;
		}

		// Read the current number of credits for the player
		// and check that the character has enough cash.
		const auto iCash = Hk::Player::GetCash(client);
		if (iCash.has_error())
		{
			PrintUserCmdText(client, std::format(L"ERR {}", Hk::Err::ErrGetText(iCash.error())));
			return;
		}

		if (global->config->repDropCost > 0 && iCash < global->config->repDropCost)
		{
			PrintUserCmdText(client, L"ERR Insufficient credits");
			return;
		}

		if (const auto repValue = Hk::Player::GetRep(client, repGroupNick.value()); repValue.has_error())
		{
			PrintUserCmdText(client, std::format(L"ERR {}", Hk::Err::ErrGetText(repValue.error())));
			return;
		}

		Hk::Player::SetRep(client, repGroupNick.value(), 0.599f);
		PrintUserCmdText(client, L"OK Reputation dropped, logout for change to take effect.");

		// Remove cash if we're charging for it.
		if (global->config->repDropCost > 0)
		{
			Hk::Player::RemoveCash(client, global->config->repDropCost);
		}
	}

	/** @ingroup MiscCommands
	 * @brief Roll a dice with the specified number of sides, or 6 is not specified.
	 */
	void UserCmdDice(ClientId client, std::optional<uint> sides)
	{
		const std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));

		const int max = sides && *sides > 1 ? static_cast<int>(std::min<uint>(*sides, INT_MAX)) : 6;
		const int number = Hk::Math::RandomInt(1, max);
		std::wstring msg = global->config->diceMessage;
		msg = ReplaceStr(msg, L"%player", charName);
		msg = ReplaceStr(msg, L"%number", std::to_wstring(number));
		msg = ReplaceStr(msg, L"%max", std::to_wstring(max));
		PrintLocalUserCmdText(client, msg, 6000.0f);
	}

	/** @ingroup MiscCommands
	 * @brief Throw the dice and tell all players within 6 km
	 */
	void UserCmdCoin(ClientId client)
	{
		const std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));

		std::wstring msg = global->config->coinMessage;
		msg = ReplaceStr(msg, L"%player", charName);
		msg = ReplaceStr(msg, L"%result", Hk::Math::RandomInt(0, 1) == 1 ? L"heads" : L"tails");
		PrintLocalUserCmdText(client, msg, 6000.0f);
	}

	void UserCmdValue(ClientId client)
	{
		auto shipValue = Hk::Player::GetShipValue(client);
		if (shipValue.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(shipValue.error()));
		}
		else
		{
			PrintUserCmdText(client, stows(std::format("{}", shipValue.value())));
		}
	}

	/** @ingroup MiscCommands
	 * @brief Activate or deactivate docking lights on your ship.
	 */
	void UserCmdLights(ClientId client)
	{
		global->mapInfo[client].lightsOn = !global->mapInfo[client].lightsOn;
		SetLights(client, global->mapInfo[client].lightsOn);
	}

	/** @ingroup MiscCommands
	 * @brief Disable/Enable your shields at will.
	 */
	void UserCmdShields(ClientId client)
	{
		global->mapInfo[client].shieldsDown = !global->mapInfo[client].shieldsDown;
		PrintUserCmdText(client, std::format(L"Shields {}", global->mapInfo[client].shieldsDown ? L"Disabled" : L"Enabled"));
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/togglelights", L"", UserCmdLights, L"Activate optional ship lights"),
	    PlayerCommand(L"/shields", L"", UserCmdShields, L"Toggles your shields on or off."),
	    PlayerCommand(L"/pos", L"", UserCmdPos, L"Prints the current absolute position of your ship."),
	    PlayerCommand(L"/stuck", L"", UserCmdStuck, L"Nudges your ship 10m away from where they currently are while stationary."),
	    PlayerCommand(L"/droprep", L"", UserCmdDropRep, L"Lowers your reputation of the current faction you are affiliated with"),
	    PlayerCommand(L"/dice", L"[sides]", UserCmdDice, L"Tosses a dice with the specified number of sides, defaulting to 6."),
	    PlayerCommand(L"/coin", L"", UserCmdCoin, L"Toss a coin and print the result in local chat."),
	    PlayerCommand(L"/value", L"", UserCmdValue, L"Prints the total value of your ship."),
	};

	/** @} */ // End of user commands

	enum class SmiteMode
	{
		Die,
	};

	//! Smite all players in radar range
	void AdminCmdSmiteAll(CCmds* cmds, std::optional<SmiteMode> mode)
	{
		const auto playerInfo = Hk::Admin::GetPlayerInfo(cmds->GetAdminName(), false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			cmds->Print("ERR Not in space");
			return;
		}

		const Vector fromShipPos = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value().first;

		pub::Audio::Tryptich music {};
		music.iDunno = 0;
		music.iDunno2 = 0;
		music.iDunno3 = 0;
		music.iMusicId = global->smiteMusicHash;
		pub::Audio::SetMusic(playerInfo.value().client, music);

		// For all players in system...
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			// Get the this player's current system and location in the system.
			ClientId client = playerData->iOnlineId;
			if (client == playerInfo.value().client)
				continue;

			if (Hk::Player::GetSystem(client) != playerInfo.value().iSystem)
				continue;

			const auto ship = Hk::Player::GetShip(client);
			if (ship.has_error())
				continue;

			const Vector playerPosition = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value().first;
			// Is player within scanner range (15K) of the sending char.
			if (Hk::Math::Distance3D(playerPosition, fromShipPos) > 14999)
				continue;

			pub::Audio::SetMusic(client, music);

			global->mapInfo[client].shieldsDown = true;

			if (mode == SmiteMode::Die)
			{
				if (const auto obj = Hk::Client::GetInspect(client); obj.has_value())
				{
					Hk::Admin::LightFuse(reinterpret_cast<IObjRW*>(obj.value()), CreateID("death_comm"), 0.0f, 0.0f, 0.0f);
				}
			}
		}

		cmds->Print("OK");
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"smiteall", L"[die]", AdminCmdSmiteAll, L"Takes the shields of all players near you, or destroys their ships as well.")),
	};
} // namespace Plugins::MiscCommands

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::MiscCommands;

// REFL_AUTO must be global namespace
REFL_AUTO(type(Config), field(repDropCost, AttrHelp("What /droprep costs, in credits.")),
    field(stuckMessage, AttrHelp("What players nearby are told when someone uses /stuck. %player is replaced with the name.")),
    field(diceMessage, AttrHelp("What players nearby are told when someone uses /dice. %player, %number and %max are replaced.")),
    field(coinMessage, AttrHelp("What players nearby are told when someone uses /coin. %player and %result are replaced.")),
    field(smiteMusicId, AttrPick(GameList::Sounds), AttrHelp("The music that is played when an admin uses .smiteall.")),
    field(enableDropRep, AttrHelp("Lets players use /droprep to leave their faction.")));

DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Misc Commands");
	pi->shortName("misc_commands");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->timers(&timers);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
