#include "WaveDefence.h"
#include "../npc_control/NPCControl.h"
#include "../solar_control/SolarControl.h"

namespace Plugins::WaveDefence
{
	using NPCControl::NpcCommunicator;
	using SolarControl::SolarCommunicator;

	// Texts of the game
	constexpr uint DEFEND_YOURSELF = 22612;
	constexpr uint MISSION_SUCCESSFUL = 21650;
	constexpr uint MISSION_FAILED = 13085;

	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Finds the functions of another plugin. This is done each time, because an admin can unload the plugin.
	 * @return The functions, or null if the plugin is not loaded.
	 */
	template<typename Communicator>
	static Communicator* FindPlugin()
	{
		return static_cast<Communicator*>(PluginCommunicator::ImportPluginCommunicator(Communicator::pluginName));
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What the players see and hear
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Shows a text of the game in the middle of the screen, as missions do.
	 * @param client The player.
	 * @param text The number of the text.
	 * @param type What it looks like.
	 */
	static void ShowMissionText(ClientId client, uint text, MissionMessageType type)
	{
		FmtStr message(0, nullptr);
		message.begin_mad_lib(text);
		message.end_mad_lib();
		pub::Player::DisplayMissionMessage(client, message, type, true);
	}

	/**
	 * @brief Plays music for a player.
	 * @param client The player.
	 * @param nickname The nickname of the music.
	 */
	static void PlayMusic(ClientId client, const std::string& nickname)
	{
		pub::Audio::Tryptich music {};
		music.iMusicId = CreateID(nickname.c_str());
		pub::Audio::SetMusic(client, music);
	}

	/**
	 * @brief Lets somebody talk to all players of a battle on the radio.
	 * @param battle The battle.
	 * @param voiceLine What is said, and by whom.
	 */
	static void Say(const Battle& battle, const VoiceLine& voiceLine)
	{
		auto* npcControl = FindPlugin<NpcCommunicator>();
		if (voiceLine.line.empty() || !npcControl)
			return;

		for (const auto& player : battle.players)
			npcControl->Say(voiceLine.npc, voiceLine.line, player.client);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Enemies
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Creates the enemies of a wave.
	 * @param system The system.
	 * @param battle The battle.
	 * @return The NPCs and the solars. Those that could not be created are not in the list. The other plugins have told the admins why.
	 */
	static std::vector<uint> CreateEnemies(SystemId system, const Battle& battle)
	{
		auto* npcControl = FindPlugin<NpcCommunicator>();
		auto* solarControl = FindPlugin<SolarCommunicator>();
		if (!npcControl || !solarControl)
			return {};

		std::vector<uint> enemies;
		const auto createAll = [&enemies](const std::map<std::wstring, int>& counts, size_t times, const auto& create) {
			for (const auto& [name, count] : counts)
			{
				for (int i = 0; i < count * static_cast<int>(times); i++)
				{
					if (const uint enemy = create(name))
						enemies.push_back(enemy);
				}
			}
		};

		const Vector& position = battle.battlefield.position;
		const Matrix rotation = EulerMatrix({0, 0, 0});
		const auto createNpc = [&](const std::wstring& name) {
			return npcControl->CreateNpc(name, position, rotation, system, true);
		};
		const auto createSolar = [&](const std::wstring& name) {
			return solarControl->CreateSolar(name, position, rotation, system, true, true);
		};

		const auto& wave = battle.battlefield.waves[battle.wave];
		createAll(wave.npcs, 1, createNpc);
		createAll(wave.npcsPerPlayer, battle.players.size(), createNpc);
		createAll(wave.solars, 1, createSolar);
		return enemies;
	}

	/**
	 * @brief Lets the enemies attack the players, whatever their faction thinks of them.
	 * @param battle The battle.
	 */
	static void MakeHostile(const Battle& battle)
	{
		constexpr float HOSTILE = -0.9f;
		for (const auto& player : battle.players)
		{
			int playerReputation = 0;
			pub::Player::GetRep(player.client, playerReputation);
			for (const uint enemy : battle.enemies)
			{
				int enemyReputation = 0;
				pub::SpaceObj::GetRep(enemy, enemyReputation);
				pub::Reputation::SetAttitude(enemyReputation, playerReputation, HOSTILE);
			}
		}
	}

	/**
	 * @brief Checks whether an enemy is destroyed. Some solars don't explode and stay where they are, but nothing is left of their hull then.
	 * @param enemy The NPC or the solar.
	 * @return True if that is the case.
	 */
	static bool IsDestroyed(uint enemy)
	{
		float hull = 0;
		float maximum = 0;
		return pub::SpaceObj::GetHealth(enemy, hull, maximum) != 0 || hull <= 0;
	}

	/**
	 * @brief Removes the enemies who are left when a battle ends.
	 * @param battle The battle.
	 */
	static void DestroyEnemies(const Battle& battle)
	{
		for (const uint enemy : battle.enemies)
		{
			if (!IsDestroyed(enemy))
				pub::SpaceObj::Destroy(enemy, DestroyType::FUSE);
		}
	}

	/** @brief Ends all battles before the plugin is unloaded, because nobody would remove the enemies afterwards. */
	Global::~Global()
	{
		for (const auto& [system, battle] : battles)
			DestroyEnemies(battle);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Battles
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Checks whether a player can fight in a system.
	 * @param player The player.
	 * @param system The system.
	 * @return False if they are somewhere else, docked, dead or offline.
	 */
	static bool IsInSpace(const GroupMember& player, SystemId system)
	{
		return Hk::Player::GetShip(player.client).has_value() && Hk::Player::GetSystem(player.client).value_or(0) == system;
	}

	/**
	 * @brief Takes the players out of a battle who have died, docked or left the system.
	 * @param system The system.
	 * @param battle The battle.
	 */
	static void RemoveLostPlayers(SystemId system, Battle& battle)
	{
		std::vector<GroupMember> remaining;
		std::vector<GroupMember> lost;
		for (const auto& player : battle.players)
			(IsInSpace(player, system) ? remaining : lost).push_back(player);
		battle.players = std::move(remaining);

		for (const auto& player : lost)
		{
			for (const auto& other : battle.players)
				PrintUserCmdText(other.client, std::format(L"{} is out of the battle.", player.character));

			// Somebody else could already be there, or they are in the character menu
			if (const auto name = Hk::Client::GetCharacterNameByID(player.client); name.has_error() || name.value() != player.character)
				continue;
			ShowMissionText(player.client, MISSION_FAILED, MissionMessageType_Failure);
			PlayMusic(player.client, global->config.failureMusic);
		}
	}

	/**
	 * @brief Brings the players to the battlefield. They don't get to the same place, because their ships would collide.
	 * @param battle The battle.
	 */
	static void MovePlayers(const Battle& battle)
	{
		for (const auto& player : battle.players)
			Hk::Player::RelocateClient(player.client, Hk::Math::RandomPlaceNear(battle.battlefield.position), EulerMatrix({0, 0, 0}));
	}

	/**
	 * @brief Starts the next wave.
	 * @param system The system.
	 * @param battle The battle.
	 * @return False if there are no enemies, so that the battle has to end.
	 */
	static bool StartWave(SystemId system, Battle& battle)
	{
		battle.enemies = CreateEnemies(system, battle);
		if (battle.enemies.empty())
		{
			Console::ConErr(
			    std::format("The battle in {} has ended, because no enemy of wave {} could be created.", battle.battlefield.system, battle.wave + 1));
			for (const auto& player : battle.players)
				PrintUserCmdText(player.client, L"The battle is over, because there are no enemies. Please tell an admin about it.");
			return false;
		}

		battle.pauseUntil = 0;
		MakeHostile(battle);
		for (const auto& player : battle.players)
			ShowMissionText(player.client, DEFEND_YOURSELF, MissionMessageType_Type2);
		Say(battle, battle.battlefield.waves[battle.wave].startLine);
		return true;
	}

	/**
	 * @brief Tells everyone that a battle was won.
	 * @param battle The battle.
	 */
	static void CelebrateVictory(const Battle& battle)
	{
		const auto winners = battle.players.front().character + (battle.players.size() == 1 ? L" has" : L" and their team have");
		Hk::Message::FMsgU(Hk::Message::FormatMsg(MessageColor::Red, MessageFormat::Normal, winners + L" defeated all waves in a Wave Defence battle."));

		for (const auto& player : battle.players)
		{
			ShowMissionText(player.client, MISSION_SUCCESSFUL, MissionMessageType_Type3);
			PlayMusic(player.client, global->config.victoryMusic);
		}
	}

	/**
	 * @brief Rewards the players for a wave whose enemies are all destroyed.
	 * @param battle The battle.
	 * @return False if it was the last one, so that the battle has to end.
	 */
	static bool EndWave(Battle& battle)
	{
		const auto& wave = battle.battlefield.waves[battle.wave++];
		Say(battle, wave.endLine);
		for (const auto& player : battle.players)
		{
			if (const auto paid = Hk::Player::AddCash(player.client, wave.reward); paid.has_error())
				PrintUserCmdText(player.client, std::format(L"Wave {} complete. No reward: {}", battle.wave, Hk::Err::ErrGetText(paid.error())));
			else
				PrintUserCmdText(player.client, std::format(L"Wave {} complete. Reward: {} credits.", battle.wave, ToMoneyStr(wave.reward)));
		}

		if (battle.wave == battle.battlefield.waves.size())
		{
			CelebrateVictory(battle);
			return false;
		}

		battle.pauseUntil = Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(global->config.pause) * 1000;
		return true;
	}

	/**
	 * @brief Looks at what has happened in a battle since the last time.
	 * @param system The system.
	 * @param battle The battle.
	 * @return False if it is over.
	 */
	static bool Continue(SystemId system, Battle& battle)
	{
		RemoveLostPlayers(system, battle);
		if (battle.players.empty())
			return false;

		if (!battle.pauseUntil)
		{
			std::erase_if(battle.enemies, IsDestroyed);
			return !battle.enemies.empty() || EndWave(battle);
		}

		if (Hk::Time::GetUnixMiliseconds() < battle.pauseUntil)
			return true;

		if (battle.wave == 0)
		{
			// A trade lane would not let go of the ship
			if (std::ranges::any_of(battle.players, [](const auto& player) { return ClientInfo[player.client].bTradelane; }))
				return true;
			MovePlayers(battle);
		}
		return StartWave(system, battle);
	}

	/** @brief Lets all battles go on. Is called once per second. */
	void CheckBattles()
	{
		std::erase_if(global->battles, [](auto& entry) {
			auto& [system, battle] = entry;
			if (Continue(system, battle))
				return false;

			DestroyEnemies(battle);
			return true;
		});
	}

	const std::vector<Timer> timers = {{CheckBattles, 1}};

	/** @brief Forgets all battles when the server stops. The plugin is only unloaded when there are no ships anymore that could be removed. */
	void Shutdown()
	{
		global->battles.clear();
	}

	/**
	 * @brief The command /wave: starts a battle for the player and their group.
	 * @param client The player.
	 */
	void UserCmdWave(ClientId client)
	{
		const SystemId system = Hk::Player::GetSystem(client).value();
		const auto& battlefields = global->config.battlefields;
		const auto battlefield = std::ranges::find_if(battlefields, [system](const auto& place) { return CreateID(place.system.c_str()) == system; });
		if (battlefield == battlefields.end())
		{
			PrintUserCmdText(client, L"There is no battlefield in this system.");
			return;
		}

		if (global->battles.contains(system))
		{
			PrintUserCmdText(client, L"There already is a battle in this system. Wait until it is over.");
			return;
		}

		const auto players = Hk::Player::GetGroupMembers(client).value();
		for (const auto& player : players)
		{
			if (!IsInSpace(player, system))
			{
				PrintUserCmdText(client,
				    player.client == client ? L"You have to be in space." : std::format(L"{} has to be in space in this system, too.", player.character));
				return;
			}
		}

		for (const ClientId other : Hk::Client::GetClientsInSystem(system))
		{
			if (std::ranges::find(players, other, &GroupMember::client) == players.end())
			{
				PrintUserCmdText(client, L"There are players in this system who are not in your group.");
				return;
			}
		}

		if (!FindPlugin<NpcCommunicator>() || !FindPlugin<SolarCommunicator>())
		{
			Console::ConErr("Wave Defence can't start a battle, because it needs the plugins NPC Control and Solar Control.");
			PrintUserCmdText(client, L"There can't be a battle now. Please tell an admin about it.");
			return;
		}

		for (const auto& player : players)
			PrintUserCmdText(player.client, std::format(L"The battle starts in {} seconds. You will be moved to the battlefield.", global->config.pause));
		global->battles[system] = {*battlefield, players, {}, 0, Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(global->config.pause) * 1000};
	}

	const std::vector commands = {
	    PlayerCommand(L"/wave", L"", UserCmdWave,
	        L"Starts a battle against waves of enemies for you and your group, if there is a battlefield in this system. All of you have to be in space."),
	};
} // namespace Plugins::WaveDefence

using namespace Plugins::WaveDefence;

REFL_AUTO(type(VoiceLine),
    field(npc, AttrPickFrom("config/npc_control.json#npcs"),
        AttrHelp(
            "Who says it: one of the NPCs from the settings of NPC Control. Players see its name and its face. It doesn't have to be an enemy of the wave.")),
    field(line, AttrHelp("The nickname of what is said. The voice of the NPC needs a line with this name. If this is empty, nothing is said.")));
REFL_AUTO(type(Wave),
    field(npcs, AttrPickFrom("config/npc_control.json#npcs"), AttrColumns("NPC", "Count"),
        AttrHelp("Which of the NPCs from the settings of NPC Control attack, and how many of each.")),
    field(npcsPerPlayer, AttrPickFrom("config/npc_control.json#npcs"), AttrColumns("NPC", "Count"),
        AttrHelp("These attack too, but this many for each player. So the wave gets harder for larger groups.")),
    field(solars, AttrPickFrom("config/solar_control.json#solars"), AttrColumns("Solar", "Count"),
        AttrHelp("Which of the solars from the settings of Solar Control have to be destroyed, for example weapon platforms, and how many of each.")),
    field(reward, AttrHelp("How many credits each player gets when all enemies of the wave are destroyed.")),
    field(startLine, AttrHelp("What is said on the radio when the wave starts.")), field(endLine, AttrHelp("What is said on the radio when it is over.")));
REFL_AUTO(type(Battlefield), field(system, AttrPick(GameList::Systems), AttrHelp("The system. There can only be one battlefield in each.")),
    field(position,
        AttrHelp("Where the players and the enemies appear in the system, in metres from the middle. y is the height. They are up to 2 km away from it.")),
    field(waves, AttrNotEmpty<std::vector<Wave>> {}, AttrHelp("The enemies, one wave after the other.")));
REFL_AUTO(type(Config), field(battlefields, AttrHelp("The places where players can start a battle with /wave.")),
    field(pause, AttrHelp("How long it takes until the battle starts, and until the next wave comes, in seconds.")),
    field(victoryMusic, AttrPick(GameList::Sounds), AttrHelp("The music for players who have defeated all waves.")),
    field(failureMusic, AttrPick(GameList::Sounds), AttrHelp("The music for players who have died or left.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Wave Defence");
	pi->shortName("wave_defence");
	pi->description("Players and their group can fight against waves of enemies, and get credits for each wave. Needs NPC Control and Solar Control.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Shutdown, &Shutdown);
}
