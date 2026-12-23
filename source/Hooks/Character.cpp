#include "Hooks/Interface.hpp"
#include "Features/Mail.hpp"
#include <random>

namespace IServerImplHook
{
	static bool CharacterInfoReq__Inner(ClientId client, bool)
	{
		TRY_HOOK
		{
			if (!ClientInfo[client].bCharSelected)
				ClientInfo[client].bCharSelected = true;
			else
			{ // pushed f1
				uint shipId = 0;
				pub::Player::GetShip(client, shipId);
				if (shipId)
				{ // in space
					ClientInfo[client].tmF1Time = Hk::Time::GetUnixMiliseconds() + FLHookConfig::i()->general.antiF1;
					return false;
				}
			}
		}
		CATCH_HOOK({})

		return true;
	}

	static void CharacterInfoReq__Catch(ClientId client)
	{
		AddKickLog(client, "Corrupt charfile?");
		Hk::Player::Kick(client);
	}

	void __stdcall CharacterInfoReq(ClientId client, bool _genArg1)
	{
		LOG_CALL(client, _genArg1);
		bool failed = false;
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__CharacterInfoReq, client, _genArg1);
		CHECK_FOR_DISCONNECT;
		if (!CharacterInfoReq__Inner(client, _genArg1))
			return;
		if (!skip)
			CALL_SERVER_OR(failed = true, Server.CharacterInfoReq(client, _genArg1));
		if (failed)
		{
			CharacterInfoReq__Catch(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__CharacterInfoReq, client, _genArg1);
	}

	std::wstring g_CharBefore;

	static bool CharacterSelect__Inner(const CHARACTER_ID& cid, ClientId client)
	{
		try
		{
			const wchar_t* charName = ToWChar(Players.GetActiveCharacterName(client));
			g_CharBefore = charName ? ToWChar(Players.GetActiveCharacterName(client)) : L"";
			ClientInfo[client].iLastExitedBaseId = 0;
			ClientInfo[client].iTradePartner = 0;
			ClientInfo[client].iGroupId = Players.GetGroupID(client);
		}
		catch (...)
		{
			AddKickLog(client, "Corrupt character file?");
			Hk::Player::Kick(client);
			return false;
		}

		Hk::Ini::CharacterSelect(cid, client);
		return true;
	}

	static void CharacterSelect__InnerAfter(const CHARACTER_ID& cId, unsigned int client)
	{
		TRY_HOOK
		{
			std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));

			if (g_CharBefore.compare(charName) != 0)
			{
				LoadUserCharSettings(client);

				if (FLHookConfig::i()->userCommands.userCmdHelp)
					PrintUserCmdText(client,
					    L"To get a list of available commands, type "
					    L"\"/help\" in chat.");

				int iHold;
				auto lstCargo = Hk::Player::EnumCargo(client, iHold);
				if (lstCargo.has_error())
				{
					Hk::Player::Kick(client);
					return;
				}
				for (const auto& cargo : lstCargo.value())
				{
					if (cargo.iCount < 0)
					{
						AddCheaterLog(charName, "Negative good-count, likely to have cheated in the past");

						Hk::Message::MsgU(std::format(L"Possible cheating detected ({})", charName.c_str()));
						Hk::Player::Ban(client, true);
						Hk::Player::Kick(client);
						return;
					}
				}

				// The server has just taken the player out of the group. This fails if there was no group or nobody is left in it.
				if (FLHookConfig::i()->general.persistGroup)
					Hk::Player::AddToGroup(client, ClientInfo[client].iGroupId);

				// event
				CAccount* acc = Players.FindAccountFromClientID(client);
				std::wstring dir = Hk::Client::GetAccountDirName(acc);
				auto pi = Hk::Admin::GetPlayerInfo(client, false);
				ProcessEvent(std::format(L"login char={} accountdirname={} id={} ip={}", charName, dir, client, pi.value().wscIP));

				MailManager::i()->SendMailNotification(client);

				// Assign their random formation id.
				// Numbers are between 0-20 (inclusive)
				// Formations are between 1-29 (inclusive)
				std::random_device dev;
				std::mt19937 rng(dev());
				std::uniform_int_distribution<std::mt19937::result_type> distNum(1, 20);
				const auto* conf = FLHookConfig::c();
				std::uniform_int_distribution<std::mt19937::result_type> distForm(0, conf->callsign.allowedFormations.size() - 1);

				auto& ci = ClientInfo[client];

				ci.formationNumber1 = distNum(rng);
				ci.formationNumber2 = distNum(rng);
				ci.formationTag = conf->callsign.allowedFormations[distForm(rng)];
			}
		}
		CATCH_HOOK({})
	}

	void __stdcall CharacterSelect(CHARACTER_ID const& cid, ClientId client)
	{
		LOG_CALL(cid, client);
		std::string charName = cid.szCharFilename;
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__CharacterSelect, charName, client);
		CHECK_FOR_DISCONNECT;
		if (!CharacterSelect__Inner(cid, client))
			return;
		if (!skip)
			CALL_SERVER(Server.CharacterSelect(cid, client));
		CharacterSelect__InnerAfter(cid, client);
		CallPluginsAfter(HookedCall::IServerImpl__CharacterSelect, charName, client);
	}
} // namespace IServerImplHook
