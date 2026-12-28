#include "Actions.hpp"

/** @brief What triggers can let players see and hear. */
namespace Plugins::Missions
{
	/**
	 * @brief Reads Act_DisplayMsg.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDisplayMsg(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint text = values.ReadInteger();
		return ForPlayers(
		    label, [text](const Mission&, ClientId client) { pub::Player::DisplayMissionMessage(client, CreateText(text), MissionMessageType_Type1, false); });
	}

	/**
	 * @brief Reads Act_ChatMsg.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadChatMsg(Values& values)
	{
		const uint label = values.ReadName("the label");
		const std::wstring text = ToWide(values.ReadRest());
		if (text.empty())
			values.AddMistake("the text is missing.");
		return ForPlayers(label, [text](const Mission&, ClientId client) { PrintUserCmdText(client, text); });
	}

	/**
	 * @brief Reads Act_DebugMsg.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDebugMsg(Values& values)
	{
		const std::string text = values.ReadRest();
		return [text](const Mission& mission, const Member&) {
			const std::string message = std::format("{}: {}", mission.definition->nickname, text);
			Console::ConInfo(message);
			for (const auto client : std::views::keys(mission.players))
				PrintUserCmdText(client, ToWide(message));
		};
	}

	/**
	 * @brief Reads Act_PopUpDialog.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPopUpDialog(Values& values)
	{
		const uint name = values.ReadName("the name of the dialog");
		const uint label = values.ReadName("the label");
		const uint title = values.ReadInteger();
		const uint text = values.ReadInteger();
		uint buttons = 0;
		while (values.HasMore())
			buttons |= ReadButton(values);
		if (!buttons)
			buttons = CENTER_OK;
		return ForPlayers(label, [=](Mission& mission, ClientId client) {
			mission.popUps[client] = name;
			pub::Player::PopUpDialog(client, CreateText(title), CreateText(text), buttons);
		});
	}

	/**
	 * @brief Reads Act_PlayMusic.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPlayMusic(Values& values)
	{
		const auto readMusic = [&values] {
			const std::string name = ToLower(values.ReadText());
			return name.empty() || name == "default" || name == "none" ? 0 : CreateID(name.c_str());
		};
		const uint label = values.ReadName("the label");
		pub::Audio::Tryptich music;
		music.spaceMusic = readMusic();
		music.dangerMusic = readMusic();
		music.battleMusic = readMusic();
		music.overrideMusic = readMusic();
		music.crossFadeSeconds = values.ReadNumber();
		music.playOnce = values.ReadFlag();
		return ForPlayers(label, [music](Mission& mission, ClientId client) {
			pub::Audio::SetMusic(client, music);
			if (const auto player = mission.players.find(client); player != mission.players.end())
				player->second.hasMusic = music.spaceMusic || music.dangerMusic || music.battleMusic || music.overrideMusic;
		});
	}

	/**
	 * @brief Reads Act_PlaySoundEffect.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPlaySoundEffect(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint sound = values.ReadName("the sound");
		return ForPlayers(label, [sound](const Mission&, ClientId client) { pub::Audio::PlaySoundEffect(client, sound); });
	}

	/**
	 * @brief Reads Act_PlayNN.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPlayNN(Values& values)
	{
		const uint label = values.ReadName("the label");
		const auto sounds = values.ReadNames();
		return ForPlayers(label, [sounds](const Mission&, ClientId client) {
			for (const uint sound : sounds)
				pub::Player::SendNNMessage(client, sound);
		});
	}

	/**
	 * @brief Reads Act_Mark.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadMark(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint name = values.ReadName("the name or the label of the target");
		const bool isMarked = values.ReadFlag();
		return ForPlayers(label, [name, isMarked](Mission& mission, ClientId client) {
			for (const auto& target : FindMembers(mission, name))
			{
				const uint object = GetSpaceId(target);
				const auto player = mission.players.find(client);
				if (!object || (target.isPlayer && target.id == client))
					continue;
				Hk::Player::MarkObj(client, object, isMarked ? 1 : 0);
				if (player == mission.players.end())
					continue;
				if (isMarked)
					player->second.marks.insert(object);
				else
					player->second.marks.erase(object);
			}
		});
	}

	/**
	 * @brief Reads an action that shows players the way.
	 * @param values The values.
	 * @param show Shows the way to a player.
	 * @return The action.
	 */
	static Action ReadWay(Values& values, const std::function<void(Mission&, ClientId, const Objective&)>& show)
	{
		const uint label = values.ReadName("the label");
		Objective objective;
		objective.text = values.ReadInteger();
		objective.system = values.ReadSystem();
		objective.position = values.ReadVector();
		objective.usesRoute = values.ReadFlag();
		const uint target = values.ReadOptionalName();
		return ForPlayers(label, [objective, target, show](Mission& mission, ClientId client) {
			Objective current = objective;
			current.object = FindObject(mission, target);
			show(mission, client, current);
		});
	}

	/**
	 * @brief Creates the reader for messages on the radio.
	 * @param read Reads the message.
	 * @return The reader.
	 */
	static ActionReader ReaderOfComm(Comm (*read)(Values&))
	{
		return [read](Values& values) -> Action {
			const Comm comm = read(values);
			return [comm](Mission& mission, const Member& activator) {
				SendComm(mission, comm, activator);
			};
		};
	}

	/** @brief The actions for what players see and hear. */
	const ActionReaders& GetMessageActions()
	{
		static const ActionReaders readers = {
		    {"displaymsg", ReadDisplayMsg},
		    {"chatmsg", ReadChatMsg},
		    {"debugmsg", ReadDebugMsg},
		    {"popupdialog", ReadPopUpDialog},
		    {"playmusic", ReadPlayMusic},
		    {"playsoundeffect", ReadPlaySoundEffect},
		    {"playnn", ReadPlayNN},
		    {"mark", ReadMark},
		    {"nnpath", [](Values& all) { return ReadWay(all, SetWaypoints); }},
		    {"setnnobj", [](Values& all) { return ReadWay(all, SetObjective); }},
		    {"sendcomm", ReaderOfComm(ReadComm)},
		    {"ethercomm", ReaderOfComm(ReadEtherComm)},
		    {"startdialog",
		        [](Values& all) -> Action {
			        const uint dialog = all.ReadPart(Part::Dialog);
			        return [dialog](Mission& mission, const Member& activator) {
				        StartDialog(mission, dialog, activator);
			        };
		        }},
		};
		return readers;
	}
} // namespace Plugins::Missions
