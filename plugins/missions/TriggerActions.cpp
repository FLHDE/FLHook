#include "Actions.hpp"

/** @brief What triggers can do with other triggers, with missions, and with who is in them. */
namespace Plugins::Missions
{
	/**
	 * @brief Chooses one of several triggers.
	 * @param triggers The triggers with their weights. If there is only one, this is its probability.
	 * @return The trigger, or 0 if none was chosen.
	 */
	static uint Choose(const Choice& triggers)
	{
		float total = triggers.size() == 1 ? 1.0f : 0.0f;
		if (triggers.size() > 1)
		{
			for (const float weight : std::views::values(triggers))
				total += std::max(0.0f, weight);
		}
		float number = Hk::Math::RandomFloat(0, total);
		for (const auto& [name, weight] : triggers)
		{
			if (weight > 0 && (number < weight || weight >= total))
				return name;
			number -= std::max(0.0f, weight);
		}
		return 0;
	}

	// Activates or deactivates a trigger. The member is the one of the branch, or nobody.
	using Switch = void (*)(Mission&, uint, const Member&);

	/**
	 * @brief Reads an action that activates or deactivates a trigger of this mission.
	 * @param change What it does with the trigger.
	 * @param isBranch Whether it is only about the activator.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadTrigger(Switch change, bool isBranch, Values& values)
	{
		const Choice triggers = values.ReadTriggers();
		return [=](Mission& mission, const Member& activator) {
			const uint trigger = Choose(triggers);
			if (trigger && (!isBranch || activator.id))
				change(mission, trigger, isBranch ? activator : Member {});
		};
	}

	/**
	 * @brief Reads an action that activates or deactivates a trigger of another mission.
	 * @param change What it does with the trigger.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadMsnTrigger(Switch change, Values& values)
	{
		const uint name = values.ReadName("the name of the mission");
		const Choice triggers = values.ReadTriggers(true);
		return [=](const Mission&, const Member&) {
			auto* other = FindMission(name);
			if (const uint trigger = Choose(triggers); trigger && other)
				change(*other, trigger, {});
		};
	}

	/**
	 * @brief Reads Act_ActMsn.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadActMsn(Values& values)
	{
		const std::string name = values.ReadText();
		const auto labels = values.ReadNames();
		return [name, labels](const Mission& mission, const Member&) {
			const auto* definition = FindDefinition(CreateID(name.c_str()));
			auto* other = definition ? StartMission(*definition) : nullptr;
			if (!other)
			{
				Console::ConWarn(std::format(
				    "The mission {} can't start {}, because it {}.", mission.definition->nickname, name, definition ? "is running already" : "does not exist"));
				return;
			}
			for (const auto& [label, members] : mission.labels)
			{
				if (std::ranges::find(labels, label) == labels.end() && std::ranges::find(labels, ALL) == labels.end())
					continue;
				for (const auto& member : members)
				{
					if (member.isPlayer)
						AddLabel(*other, member, label);
				}
			}
		};
	}

	/**
	 * @brief Reads Act_LeaveMsn.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLeaveMsn(Values& values)
	{
		enum class Result
		{
			Silent,
			Success,
			Failure
		};
		constexpr uint SUCCESS_TEXT = 1231;
		const uint label = values.ReadName("the label");
		const auto result = values.ReadOneOf<Result>({{"silent", Result::Silent}, {"success", Result::Success}, {"failure", Result::Failure}}, Result::Silent);
		const uint text = values.ReadInteger();
		return ForPlayers(label, [result, text](Mission& mission, ClientId client) {
			RemovePlayer(mission, client);
			if (result == Result::Silent)
				return;

			const bool isSuccess = result == Result::Success;
			pub::Audio::Tryptich music;
			music.overrideMusic = CreateID(isSuccess ? "music_victory" : "music_failure");
			music.playOnce = true;
			music.crossFadeSeconds = isSuccess ? 0.25f : 1.0f;
			pub::Audio::SetMusic(client, music);
			if (isSuccess)
				pub::Player::DisplayMissionMessage(client, CreateText(SUCCESS_TEXT), MissionMessageType_Type3, false);
			else if (text)
				pub::Player::DisplayMissionMessage(client, CreateText(text), MissionMessageType_Type1, false);
		});
	}

	/**
	 * @brief Reads an action that gives a label to somebody, or takes it.
	 * @param change What it does.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLabel(void (*change)(Mission&, const Member&, uint), Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint label = values.ReadName("the new label");
		return [=](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
				change(mission, member, label);
		};
	}

	/** @brief The actions for triggers and missions. */
	const ActionReaders& GetTriggerActions()
	{
		static const ActionReaders readers = {
		    {"acttrig", std::bind_front(ReadTrigger, ActivateTrigger, false)},
		    {"deacttrig", std::bind_front(ReadTrigger, DeactivateTrigger, false)},
		    {"acttrigbranch", std::bind_front(ReadTrigger, ActivateTrigger, true)},
		    {"deacttrigbranch", std::bind_front(ReadTrigger, DeactivateTrigger, true)},
		    {"actmsntrig", std::bind_front(ReadMsnTrigger, ActivateTrigger)},
		    {"deactmsntrig", std::bind_front(ReadMsnTrigger, DeactivateTrigger)},
		    {"actmsn", ReadActMsn},
		    {"terminatemsn",
		        [](Values&) -> Action {
			        return [](Mission& mission, const Member&) {
				        mission.isOver = true;
			        };
		        }},
		    {"setmsnresult",
		        [](Values& all) -> Action {
			        const bool isSuccess = all.ReadOneOf<bool>({{"success", true}, {"failure", false}}, false);
			        return [isSuccess](Mission& mission, const Member&) {
				        mission.hasSucceeded = isSuccess;
			        };
		        }},
		    {"leavemsn", ReadLeaveMsn},
		    {"addlabel", std::bind_front(ReadLabel, AddLabel)},
		    {"removelabel", std::bind_front(ReadLabel, RemoveLabel)},
		};
		return readers;
	}
} // namespace Plugins::Missions
