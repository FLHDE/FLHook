#include "MiscCommands.h"

namespace Plugins::MiscCommands
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		auto& config = global->config;
		global->smiteMusicHash = CreateID(config.smiteMusic.c_str());
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->mapInfo.erase(client);
	}

	/** @brief Keeps the shields down of those who have switched them off. Is called once per second. */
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

	/**
	 * @brief Switches the docking lights on or off.
	 * @param client The player.
	 * @param lightsStatus Whether they should be on.
	 */
	static void SetLights(ClientId client, bool lightsStatus)
	{
		auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
		{
			PrintUserCmdText(client, L"You have to be in space.");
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
			PrintUserCmdText(client, std::format(L"Your lights are {}.", lightsStatus ? L"on" : L"off"));
		else
			PrintUserCmdText(client, L"Your ship has no such lights.");
	}

	/**
	 * @brief The command /pos: shows the position of the ship.
	 * @param client The player.
	 */
	void UserCmdPos(ClientId client)
	{
		const auto playerInfo = Hk::Admin::GetPlayerInfo(client, false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			PrintUserCmdText(client, L"You have to be in space.");
			return;
		}

		auto [pos, rot] = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value();

		Vector erot = Hk::Math::MatrixToEuler(rot);

		// Whole numbers, because small negative ones would be shown as "-0"
		PrintUserCmdText(client,
		    std::format(L"Position {} {} {}, orientation {} {} {}",
		        std::lround(pos.x),
		        std::lround(pos.y),
		        std::lround(pos.z),
		        std::lround(erot.x),
		        std::lround(erot.y),
		        std::lround(erot.z)));
	}

	/**
	 * @brief The command /stuck: moves the ship by 15 meters.
	 * @param client The player.
	 */
	void UserCmdStuck(ClientId client)
	{
		std::wstring wscCharname = ToWChar(Players.GetActiveCharacterName(client));

		const auto playerInfo = Hk::Admin::GetPlayerInfo(client, false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			PrintUserCmdText(client, L"You have to be in space.");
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
			PrintUserCmdText(client, L"Your ship has to stand still.");
			return;
		}

		auto [pos, rot] = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value();
		pos.x += 15;
		pos.y += 15;
		pos.z += 15;
		Hk::Player::RelocateClient(client, pos, rot);

		std::wstring wscMsg = global->config.stuckMessage;
		wscMsg = ReplaceStr(wscMsg, L"%player", wscCharname);
		PrintLocalUserCmdText(client, wscMsg, 6000.0f);
	}

	/**
	 * @brief The command /droprep: ends the affiliation with a faction.
	 * @param client The player.
	 */
	void UserCmdDropRep(ClientId client)
	{
		auto repGroupNick = Hk::Player::GetAffiliation(client);
		if (repGroupNick.has_error())
		{
			PrintUserCmdText(client, L"You don't belong to a faction.");
			return;
		}

		if (!Hk::Player::CanPay(client, global->config.dropRepCost))
			return;

		if (const auto repValue = Hk::Player::GetRep(client, repGroupNick.value()); repValue.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(repValue.error()));
			return;
		}

		Hk::Player::SetRep(client, repGroupNick.value(), 0.599f);
		PrintUserCmdText(client, L"Your reputation is lowered. Log out for this to take effect.");
		Hk::Player::RemoveCash(client, global->config.dropRepCost);
	}

	/**
	 * @brief The command /dice: rolls a dice, and shows everyone nearby the result.
	 * @param client The player.
	 * @param sides How many sides the dice has. Without it, there are 6.
	 */
	void UserCmdDice(ClientId client, std::optional<uint> sides)
	{
		const std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));

		const int max = sides && *sides > 1 ? static_cast<int>(std::min<uint>(*sides, INT_MAX)) : 6;
		const int number = Hk::Math::RandomInt(1, max);
		std::wstring msg = global->config.diceMessage;
		msg = ReplaceStr(msg, L"%player", charName);
		msg = ReplaceStr(msg, L"%number", std::to_wstring(number));
		msg = ReplaceStr(msg, L"%max", std::to_wstring(max));
		PrintLocalUserCmdText(client, msg, 6000.0f);
	}

	/**
	 * @brief The command /coin: tells all players within 6 km whether it is heads or tails.
	 * @param client The player.
	 */
	void UserCmdCoin(ClientId client)
	{
		const std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));

		std::wstring msg = global->config.coinMessage;
		msg = ReplaceStr(msg, L"%player", charName);
		msg = ReplaceStr(msg, L"%result", Hk::Math::RandomInt(0, 1) == 1 ? L"heads" : L"tails");
		PrintLocalUserCmdText(client, msg, 6000.0f);
	}

	/**
	 * @brief The command /value: shows how much the ship is worth with everything in it.
	 * @param client The player.
	 */
	void UserCmdValue(ClientId client)
	{
		auto shipValue = Hk::Player::GetShipValue(client);
		if (shipValue.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(shipValue.error()));
		}
		else
		{
			PrintUserCmdText(client, std::format(L"Your ship is worth {} credits.", ToMoneyStr(static_cast<int64>(shipValue.value()))));
		}
	}

	/**
	 * @brief The command /lights toggle: switches the docking lights on or off.
	 * @param client The player.
	 */
	void UserCmdLights(ClientId client)
	{
		global->mapInfo[client].lightsOn = !global->mapInfo[client].lightsOn;
		SetLights(client, global->mapInfo[client].lightsOn);
	}

	/**
	 * @brief The command /shields: switches the shields on or off.
	 * @param client The player.
	 */
	void UserCmdShields(ClientId client)
	{
		global->mapInfo[client].shieldsDown = !global->mapInfo[client].shieldsDown;
		PrintUserCmdText(client, std::format(L"Your shields are {}.", global->mapInfo[client].shieldsDown ? L"off" : L"on"));
	}

	const std::vector commands = {
	    PlayerCommand(L"/lights toggle", L"", UserCmdLights, L"Switches the lights of your ship on or off, if it has some at its docking point."),
	    PlayerCommand(L"/shields", L"", UserCmdShields, L"Switches your shields on or off."),
	    PlayerCommand(L"/pos", L"", UserCmdPos, L"Shows the position of your ship."),
	    PlayerCommand(L"/stuck", L"", UserCmdStuck, L"Moves your ship a few metres, if it is stuck and stands still."),
	    PlayerCommand(L"/droprep", L"", UserCmdDropRep, L"Lowers your reputation with the faction that you belong to, so that you can leave it."),
	    PlayerCommand(L"/dice", L"[sides]", UserCmdDice, L"Rolls a dice, and shows the result to everyone nearby. It has 6 sides if you type no number."),
	    PlayerCommand(L"/coin", L"", UserCmdCoin, L"Tosses a coin, and shows the result to everyone nearby."),
	    PlayerCommand(L"/value", L"", UserCmdValue, L"Shows how much your ship is worth, with its equipment and cargo."),
	};

	/** @brief What the admin wants to have destroyed. Without it, only the shields go down. */
	enum class SmiteMode
	{
		Die,
	};

	/**
	 * @brief The admin command "smiteall": destroys the ships of all players in the range of the scanner, or only their shields.
	 * @param cmds Who has typed the command.
	 * @param mode What is done with the ships.
	 */
	void AdminCmdSmiteAll(CCmds* cmds, std::optional<SmiteMode> mode)
	{
		const auto playerInfo = Hk::Admin::GetPlayerInfo(cmds->GetAdminName(), false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			cmds->Fail("You have to be in space.");
			return;
		}

		const Vector fromShipPos = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value().first;

		pub::Audio::Tryptich music {};
		music.iDunno = 0;
		music.iDunno2 = 0;
		music.iDunno3 = 0;
		music.iMusicId = global->smiteMusicHash;
		pub::Audio::SetMusic(playerInfo.value().client, music);

		uint count = 0;
		for (const ClientId client : Hk::Client::GetClientsInSystem(playerInfo.value().iSystem))
		{
			if (client == playerInfo.value().client)
				continue;

			const auto ship = Hk::Player::GetShip(client);
			if (ship.has_error())
				continue;

			const Vector playerPosition = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value().first;
			// Farther than the scanner reaches
			if (Hk::Math::Distance3D(playerPosition, fromShipPos) > 14999)
				continue;

			count++;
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

		const auto* done = mode == SmiteMode::Die ? "Destroyed the ships" : "Took down the shields";
		cmds->Print(count ? std::format("{} of {} player{}.", done, count, count == 1 ? "" : "s") : "There is nobody else nearby.");
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"smiteall", L"[die]", AdminCmdSmiteAll, L"Takes the shields of all players near you, or destroys their ships as well.")),
	};
} // namespace Plugins::MiscCommands

using namespace Plugins::MiscCommands;

REFL_AUTO(type(Config), field(dropRepCost, AttrHelp("What this costs, in credits.")),
    field(stuckMessage, AttrHelp("What players nearby are told when someone uses /stuck. %player is replaced with the name.")),
    field(diceMessage, AttrHelp("What players nearby are told when someone uses /dice. %player, %number and %max are replaced.")),
    field(coinMessage, AttrHelp("What players nearby are told when someone uses /coin. %player and %result are replaced.")),
    field(smiteMusic, AttrPick(GameList::Sounds), AttrHelp("The music that is played when an admin uses .smiteall.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Misc Commands");
	pi->shortName("misc_commands");
	pi->description("Small commands that need no plugin of their own: ship lights, shields, the position, the value of the ship, coins and dice, and help for "
	                "ships that are stuck.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
