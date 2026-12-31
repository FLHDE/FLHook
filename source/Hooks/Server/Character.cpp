#include "Hooks/Interface.hpp"
#include "Fixes/Fixes.hpp"
#include "Commands/Commands.hpp"
#include "Helpers/Helpers.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Lets a player who presses F1 in space wait before they get to the character menu.
	 * @param client The player.
	 * @return False if the player has to wait.
	 */
	static bool BeforeCharacterInfoReq(ClientId client, bool)
	{
		TRY_HOOK
		{
			if (!ClientInfo[client].wasInCharacterMenu)
				ClientInfo[client].wasInCharacterMenu = true;
			else
			{ // they were playing, and have pressed F1
				uint shipId = 0;
				pub::Player::GetShip(client, shipId);
				if (shipId)
				{
					ClientInfo[client].f1Time = Hk::Time::GetUnixMiliseconds() + FLHookConfig::Get()->general.antiF1;
					return false;
				}
			}
		}
		CATCH_HOOK({})

		return true;
	}

	/**
	 * @brief Kicks a player whose character the server can't read.
	 * @param client The player.
	 */
	static void HandleFailedCharacterInfoReq(ClientId client)
	{
		AddKickLog(client, "Corrupt charfile?");
		Hk::Player::Kick(client);
	}

	/** @brief Called when a player opens the character menu. */
	void __stdcall CharacterInfoReq(ClientId client, bool unknown1)
	{
		LOG_CALL(client, unknown1);
		// This is FLHook when it creates a character (see Hk::Player::NewCharacter). There is no player who could be sent a list of characters.
		if (client > MAX_CLIENT_ID)
			return;

		bool failed = false;
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__CharacterInfoReq, client, unknown1);
		CHECK_FOR_DISCONNECT;
		if (!BeforeCharacterInfoReq(client, unknown1))
			return;
		if (!skip)
			CALL_SERVER_OR(failed = true, Server.CharacterInfoReq(client, unknown1));
		ClientInfo[client].ship = 0;
		if (failed)
		{
			HandleFailedCharacterInfoReq(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__CharacterInfoReq, client, unknown1);
	}

	static std::wstring characterBefore;

	/**
	 * @brief Remembers the character until now, and reads the values that FLHook has stored for the new one.
	 * @param characterId The new character.
	 * @param client The player.
	 * @return False if the character can't be used.
	 */
	static bool BeforeCharacterSelect(const CHARACTER_ID& characterId, ClientId client)
	{
		try
		{
			const wchar_t* characterName = ToWChar(Players.GetActiveCharacterName(client));
			characterBefore = characterName ? characterName : L"";
			ClientInfo[client].lastExitedBaseId = 0;
			ClientInfo[client].tradePartner = 0;
			ClientInfo[client].groupId = Players.GetGroupID(client);
		}
		catch (...)
		{
			AddKickLog(client, "Corrupt character file?");
			Hk::Player::Kick(client);
			return false;
		}

		// Someone who takes the same character again may go on with the mission
		if (strcmp(Players[client].charFile.szCharFilename, characterId.szCharFilename) != 0)
			Fixes::AbortMission(client);

		Hk::Ini::CharacterSelect(characterId, client);
		return true;
	}

	/**
	 * @brief Bans a player if there is less than nothing of something in the cargo hold.
	 * @param client The player.
	 * @param characterName The name of the character.
	 * @return False if the player may not play.
	 */
	static bool CheckCargo(ClientId client, const std::wstring& characterName)
	{
		int freeSpace = 0;
		const auto cargoList = Hk::Player::EnumCargo(client, freeSpace);
		if (cargoList.has_error())
		{
			Hk::Player::Kick(client);
			return false;
		}

		if (std::ranges::none_of(cargoList.value(), [](const CargoInfo& cargo) { return cargo.count < 0; }))
			return true;

		AddCheaterLog(characterName, "Negative good-count, likely to have cheated in the past");
		Hk::Message::MsgU(std::format(L"Possible cheating detected ({})", characterName));
		Hk::Player::Ban(client, true);
		Hk::Player::Kick(client);
		return false;
	}

	/**
	 * @brief Gives a player a random callsign for the radio, e.g. "Navy Lambda 1-6".
	 * @param client The player.
	 */
	static void ChooseFormation(ClientId client)
	{
		auto& info = ClientInfo[client];
		info.formationNumber1 = Hk::Math::RandomInt(1, 20);
		info.formationNumber2 = Hk::Math::RandomInt(1, 20);
		if (const auto& formations = FLHookConfig::GetConst()->callsign.allowedFormations; !formations.empty())
			info.formationTag = formations[Hk::Math::RandomInt(0, formations.size() - 1)];
	}

	/**
	 * @brief Tells a player who has logged in about their mail and /help. This comes after the plugins, because the greeting is one of their messages.
	 * @param client The player.
	 */
	static void ShowLoginMessages(ClientId client)
	{
		TRY_HOOK
		{
			MailManager::Get()->SendMailNotification(client);

			if (FLHookConfig::Get()->messages.helpMessage && FindCommand(GetPlayerCommands(), L"/help").command)
				PrintUserCmdText(client, L"To get a list of available commands, type \"/help\" in chat.");
		}
		CATCH_HOOK({})
	}

	/**
	 * @brief Prepares everything for a character that has just been selected.
	 * @param client The player.
	 * @return True if the player plays with this character now, and did not before.
	 */
	static bool AfterCharacterSelect(ClientId client)
	{
		TRY_HOOK
		{
			const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
			if (characterBefore == characterName)
				return false;

			CallPluginsAfter(HookedCall::FLHook__LoadCharacterSettings, client);

			if (!CheckCargo(client, characterName))
				return false;

			// The server has just taken the player out of the group. This fails if there was no group or nobody is left in it.
			if (FLHookConfig::Get()->general.persistGroup)
				Hk::Player::AddToGroup(client, ClientInfo[client].groupId);

			const std::wstring dir = Hk::Client::GetAccountDirName(Players.FindAccountFromClientID(client));
			ProcessEvent(std::format(L"login char={} accountdirname={} id={} ip={}", characterName, dir, client, Hk::Admin::GetPlayerIP(client)));

			ChooseFormation(client);
			return true;
		}
		CATCH_HOOK({})
		return false;
	}

	/** @brief Called when a player selects a character. */
	void __stdcall CharacterSelect(CHARACTER_ID const& characterId, ClientId client)
	{
		LOG_CALL(characterId, client);
		std::string characterName = characterId.szCharFilename;
		// With the button to respawn, the game goes to the character menu and selects the same character again. So only the destroyed ship tells the
		// difference.
		if (characterName != Players[client].charFile.szCharFilename)
			ClientInfo[client].isRespawning = false;
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__CharacterSelect, characterName, client);
		CHECK_FOR_DISCONNECT;
		if (!BeforeCharacterSelect(characterId, client))
			return;
		if (!skip)
			CALL_SERVER(Server.CharacterSelect(characterId, client));
		const bool isLogin = AfterCharacterSelect(client);
		CallPluginsAfter(HookedCall::IServerImpl__CharacterSelect, characterName, client);
		if (isLogin)
			ShowLoginMessages(client);
		ClientInfo[client].isRespawning = false;
	}
} // namespace IServerImplHook
