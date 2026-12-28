#include "MiscCommands.hpp"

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
		global->info.erase(client);
	}

	/** @brief Keeps the shields down of those who have switched them off. Is called once per second. */
	void OneSecondTimer()
	{
		// Drop player shields and keep them down.
		for (const auto& [id, info] : global->info)
		{
			if (auto characterName = Hk::Client::GetCharacterNameByID(id); info.shieldsDown && characterName.has_value())
			{
				if (const auto playerInfo = Hk::Admin::GetPlayerInfo(characterName.value(), false); playerInfo.has_value() && playerInfo.value().ship)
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

		bool hasLights = false;
		for (st6::list<EquipDesc> const& equipment = Players[client].equipDescList.equip; const auto& item : equipment)
		{
			std::string hardpoint = ToLower(item.szHardPoint.value);
			if (hardpoint.find("dock") != std::string::npos)
			{
				XActivateEquip activation;
				activation.bActivate = lightsStatus;
				activation.iSpaceId = ship.value();
				activation.sId = item.sId;
				Server.ActivateEquip(client, activation);
				hasLights = true;
			}
		}

		if (hasLights)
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

		auto [position, orientation] = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value();

		Vector angles = Hk::Math::MatrixToEuler(orientation);

		// Whole numbers, because small negative ones would be shown as "-0"
		PrintUserCmdText(client,
		    std::format(L"Position {} {} {}, orientation {} {} {}",
		        std::lround(position.x),
		        std::lround(position.y),
		        std::lround(position.z),
		        std::lround(angles.x),
		        std::lround(angles.y),
		        std::lround(angles.z)));
	}

	/**
	 * @brief The command /stuck: moves the ship by 15 meters.
	 * @param client The player.
	 */
	void UserCmdStuck(ClientId client)
	{
		std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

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

		auto [position, orientation] = Hk::Solar::GetLocation(playerInfo.value().ship, IdType::Ship).value();
		position.x += 15;
		position.y += 15;
		position.z += 15;
		Hk::Player::RelocateClient(client, position, orientation);

		std::wstring message = global->config.stuckMessage;
		message = ReplaceStr(message, L"%player", characterName);
		PrintLocalUserCmdText(client, message, 6000.0f);
	}

	/**
	 * @brief The command /droprep: ends the affiliation with a faction.
	 * @param client The player.
	 */
	void UserCmdDropRep(ClientId client)
	{
		auto repGroup = Hk::Player::GetAffiliation(client);
		if (repGroup.has_error())
		{
			PrintUserCmdText(client, L"You don't belong to a faction.");
			return;
		}

		if (!Hk::Player::CanPay(client, global->config.dropRepCost))
			return;

		if (const auto reputation = Hk::Player::GetRep(client, repGroup.value()); reputation.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(reputation.error()));
			return;
		}

		Hk::Player::SetRep(client, repGroup.value(), 0.599f);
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
		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		const int max = sides && *sides > 1 ? static_cast<int>(std::min<uint>(*sides, INT_MAX)) : 6;
		const int number = Hk::Math::RandomInt(1, max);
		std::wstring message = global->config.diceMessage;
		message = ReplaceStr(message, L"%player", characterName);
		message = ReplaceStr(message, L"%number", std::to_wstring(number));
		message = ReplaceStr(message, L"%max", std::to_wstring(max));
		PrintLocalUserCmdText(client, message, 6000.0f);
	}

	/**
	 * @brief The command /coin: tells all players within 6 km whether it is heads or tails.
	 * @param client The player.
	 */
	void UserCmdCoin(ClientId client)
	{
		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		std::wstring message = global->config.coinMessage;
		message = ReplaceStr(message, L"%player", characterName);
		message = ReplaceStr(message, L"%result", Hk::Math::RandomInt(0, 1) == 1 ? L"heads" : L"tails");
		PrintLocalUserCmdText(client, message, 6000.0f);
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
		global->info[client].lightsOn = !global->info[client].lightsOn;
		SetLights(client, global->info[client].lightsOn);
	}

	/**
	 * @brief The command /shields: switches the shields on or off.
	 * @param client The player.
	 */
	void UserCmdShields(ClientId client)
	{
		global->info[client].shieldsDown = !global->info[client].shieldsDown;
		PrintUserCmdText(client, std::format(L"Your shields are {}.", global->info[client].shieldsDown ? L"off" : L"on"));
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
	 * @param admin Who has typed the command.
	 * @param mode What is done with the ships.
	 */
	void AdminCmdSmiteAll(CCmds* admin, std::optional<SmiteMode> mode)
	{
		const auto playerInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
		if (playerInfo.has_error() || !playerInfo.value().ship)
		{
			admin->Fail("You have to be in space.");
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
		for (const ClientId client : Hk::Client::GetClientsInSystem(playerInfo.value().systemId))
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

			global->info[client].shieldsDown = true;

			if (mode == SmiteMode::Die)
			{
				if (const auto obj = Hk::Client::GetInspect(client); obj.has_value())
				{
					Hk::Admin::LightFuse(reinterpret_cast<IObjRW*>(obj.value()), CreateID("death_comm"), 0.0f, 0.0f, 0.0f);
				}
			}
		}

		const auto* done = mode == SmiteMode::Die ? "Destroyed the ships" : "Took down the shields";
		admin->Print(count ? std::format("{} of {} player{}.", done, count, count == 1 ? "" : "s") : "There is nobody else nearby.");
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"smiteall", L"[die]", AdminCmdSmiteAll, L"Takes the shields of all players near you, or destroys their ships as well.")),
	};
} // namespace Plugins::MiscCommands

using namespace Plugins::MiscCommands;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Misc Commands");
	info->SetShortName("misc_commands");
	info->SetDescription(
	    "Small commands that need no plugin of their own: ship lights, shields, the position, the value of the ship, coins and dice, and help for "
	    "ships that are stuck.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetAdminCommands(&adminCommands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
