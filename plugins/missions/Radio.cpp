#include "Missions.hpp"

/** @brief Messages on the radio, and dialogs that consist of them. */
namespace Plugins::Missions
{
	/**
	 * @brief Reads the lines of a message, and what follows them.
	 * @param values The values.
	 * @param comm Receives them.
	 */
	static void ReadLines(Values& values, Comm& comm)
	{
		while (values.HasMore() && !values.IsNumberNext())
			comm.lines.push_back(values.ReadName("the line"));
		if (comm.lines.empty())
			values.AddMistake("the lines are missing.");
		comm.delay = std::max(0.0f, values.ReadNumber(comm.delay));
		comm.isGlobal = values.ReadFlag();
	}

	/** @brief Reads a message on the radio from somebody in space. */
	Comm ReadComm(Values& values)
	{
		Comm comm;
		comm.name = values.ReadName("the name of the message");
		comm.receiver = values.ReadName("the receiver");
		comm.sender = values.ReadName("the sender");
		ReadLines(values, comm);
		return comm;
	}

	/** @brief Reads a message on the radio from somebody who is not in space. */
	Comm ReadEtherComm(Values& values)
	{
		Comm comm;
		comm.delay = 0.5f;
		comm.name = values.ReadName("the name of the message");
		comm.receiver = values.ReadName("the receiver");
		Speaker speaker;
		speaker.voice = values.ReadName("the voice");
		ReadLines(values, comm);
		speaker.text = values.ReadInteger();
		speaker.costume = values.ReadCostume();
		comm.speaker = speaker;
		return comm;
	}

	/**
	 * @brief Finds out what somebody in space looks like.
	 * @param object The solar or the ship.
	 * @return The look.
	 */
	static const Costume& GetCostume(const CEqObj& object)
	{
		constexpr size_t COSTUME = 0x108;
		return *reinterpret_cast<const Costume*>(reinterpret_cast<const char*>(&object) + COSTUME);
	}

	/** @brief Lets somebody say something on the radio. */
	void SendComm(Mission& mission, const Comm& comm, const Member& activator)
	{
		constexpr mstime LONGEST_TIME = 10'000;
		uint sender = 0;
		Speaker speaker = comm.speaker.value_or(Speaker {});
		if (!comm.speaker)
		{
			sender = FindObject(mission, comm.sender);
			const auto* object = ::FindObject(sender);
			if (object)
			{
				speaker.costume = GetCostume(*object);
				pub::SpaceObj::GetVoiceID(sender, speaker.voice);
			}
			else
				sender = 0;
		}

		RunningComm& running = mission.comms[comm.name];
		running = {.lastLine = comm.lines.back(), .sender = {false, sender}, .end = GetNow() + LONGEST_TIME};
		if (!sender && !comm.speaker) // The mission goes on as if somebody had said it
			return;

		std::vector<uint> lines = comm.lines;
		for (const auto& member : FindMembers(mission, comm.receiver, activator))
		{
			const uint receiver = GetSpaceId(member);
			if (!receiver || receiver == sender)
				continue;
			running.receivers.insert(receiver);
			pub::SpaceObj::SendComm(
			    sender, receiver, speaker.voice, &speaker.costume, speaker.text, lines.data(), static_cast<int>(lines.size()), 0, comm.delay, comm.isGlobal);
		}
	}

	/**
	 * @brief Lets the next one in a dialog speak.
	 * @param mission The mission.
	 * @param dialog The dialog.
	 */
	static void SendNext(Mission& mission, RunningDialog& dialog)
	{
		const Comm& comm = (*dialog.comms)[dialog.next++];
		dialog.waitsFor = comm.name;
		SendComm(mission, comm, dialog.activator);
	}

	/** @brief Starts a dialog. */
	void StartDialog(Mission& mission, uint name, const Member& activator)
	{
		const auto& comms = mission.definition->dialogs.at(name);
		if (!comms.empty())
			SendNext(mission, mission.dialogs.emplace_back(RunningDialog {.comms = &comms, .activator = activator}));
	}

	/** @brief Lets dialogs go on after a message is over, and ends messages that nobody has heard. */
	void ContinueDialogs(Mission& mission, uint completed)
	{
		if (completed)
		{
			for (auto& dialog : mission.dialogs)
			{
				if (dialog.waitsFor != completed)
					continue;
				dialog.waitsFor = 0;
				if (dialog.next < dialog.comms->size())
					SendNext(mission, dialog);
			}
			std::erase_if(mission.dialogs, [](const auto& dialog) { return dialog.waitsFor == 0; });
			return;
		}

		// Nobody has heard these, for example because they are not in space
		const mstime now = GetNow();
		std::erase_if(mission.comms, [&](const auto& entry) {
			const auto& [name, comm] = entry;
			if (now < comm.end)
				return false;
			Raise({.type = EventType::CommComplete, .who = comm.sender, .place = name, .mission = mission.id});
			return true;
		});
	}
} // namespace Plugins::Missions
