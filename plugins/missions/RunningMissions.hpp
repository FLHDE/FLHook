#pragma once
#include "Definitions.hpp"

/** @brief Missions that are running, and who is in them. */
namespace Plugins::Missions
{
	/** @brief A trigger that waits for its condition. */
	struct ActiveTrigger final
	{
		const Trigger* trigger = nullptr;
		Member branch;             // The condition only counts for this one. Nobody if the trigger is not a branch.
		bool isNew = true;         // it was not checked yet
		bool isOver = false;       // it has done everything, or was switched off
		std::optional<mstime> end; // of a timer
		int count = 0;             // how often something has happened
	};

	/** @brief A ship or a solar that a mission has created. */
	struct SpaceObject final
	{
		uint id = 0;
		bool isShip = false;
		uint system = 0;
		uint leader = 0; // of its formation. 0 if it is in none.

		const std::vector<Order>* orders = nullptr;
		size_t nextOrder = 0;
		IsDone isDone;           // checks the last order
		bool isObedient = false; // it does what it is told even if it is attacked
	};

	/** @brief What a player has to do. */
	struct Objective final
	{
		uint text = 0;
		uint system = 0; // 0 if there is only a text
		Vector position {};
		uint object = 0;
		bool usesRoute = false;
	};

	/** @brief What a mission has given to a player. */
	struct Participant final
	{
		std::set<uint> marks;
		std::set<uint> lockedDocks;
		bool hasMusic = false;
		std::optional<Objective> objective;
		std::vector<Waypoint> way; // to the objective, as the player sees it
		uint base = 0;             // where the player was when the way was sent, 0 in space
		mstime lastUpdate = 0;     // of the way
	};

	/** @brief A message on the radio that somebody is listening to. */
	struct RunningComm final
	{
		uint lastLine = 0;
		Member sender;
		std::set<uint> receivers;
		mstime end = 0; // when it counts as complete, even if nobody has heard it
	};

	/** @brief A dialog that is not over yet. */
	struct RunningDialog final
	{
		const std::vector<Comm>* comms = nullptr;
		size_t next = 0;
		uint waitsFor = 0; // the name of the message before
		Member activator;
	};

	/** @brief A mission that is running. */
	struct Mission final
	{
		const Definition* definition = nullptr;
		uint id = 0;
		std::list<ActiveTrigger> triggers;   // in the order in which they were activated
		std::set<const Trigger*> finished;   // those that can't do anything again
		std::map<uint, SpaceObject> objects; // by their names
		std::map<uint, std::vector<Member>> labels;
		std::map<uint, Participant> players;
		std::map<uint, uint> popUps; // the last one that each player has got, even if they are not in the mission
		std::map<uint, RunningComm> comms;
		std::list<RunningDialog> dialogs;
		bool isFromBoard = false;
		bool hasSucceeded = false;
		bool isOver = false;
	};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Missions and triggers
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds a running mission.
	 * @param name Its name.
	 * @return The mission, or null if it is not running.
	 */
	Mission* FindMission(uint name);

	/**
	 * @brief Starts a mission.
	 * @param definition The mission.
	 * @return The mission, or null if it is running already.
	 */
	Mission* StartMission(const Definition& definition);

	/**
	 * @brief Ends a mission at once. What it has created disappears, except for what has a life time. A trigger has to set Mission::isOver instead.
	 * @param mission The mission. It does not exist any more afterwards.
	 */
	void EndMission(Mission& mission);

	/**
	 * @brief Activates a trigger.
	 * @param mission The mission.
	 * @param name The name of the trigger.
	 * @param branch If this is somebody, a copy of the trigger is activated whose condition only counts for them.
	 */
	void ActivateTrigger(Mission& mission, uint name, const Member& branch = {});

	/**
	 * @brief Switches off a trigger.
	 * @param mission The mission.
	 * @param name The name of the trigger.
	 * @param branch If this is somebody, only their copy of the trigger is switched off.
	 */
	void DeactivateTrigger(Mission& mission, uint name, const Member& branch = {});

	/** @brief Called for each update of the server. Lets the triggers do what they have to. */
	void Update();

	/**
	 * @brief Finds the time.
	 * @return The milliseconds since 1970.
	 */
	mstime GetNow();

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Members
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds the ship of a player, or the object itself.
	 * @param member The player or the object.
	 * @return The object in space, or 0 if it does not exist or the player has no ship.
	 */
	uint GetSpaceId(const Member& member);

	/**
	 * @brief Checks whether a player is online and has selected a character.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool IsPlaying(ClientId client);

	/**
	 * @brief Finds who has a name or a label.
	 * @param mission The mission.
	 * @param name The name, the label, the nickname of a solar of the game, or one of the names with a special meaning.
	 * @param activator Who has met the condition.
	 * @return All of them. This is a copy, so the mission can change meanwhile.
	 */
	std::vector<Member> FindMembers(const Mission& mission, uint name, const Member& activator = {});

	/**
	 * @brief Checks whether a name or a label means somebody.
	 * @param mission The mission.
	 * @param name The name or the label.
	 * @param member The player or the object.
	 * @return True if that is the case.
	 */
	bool IsMeant(const Mission& mission, uint name, const Member& member);

	/**
	 * @brief Finds an object by its name, or the ship of the first player with a label.
	 * @param mission The mission.
	 * @param name The name or the label.
	 * @return The object in space, or 0 if there is none.
	 */
	uint FindObject(const Mission& mission, uint name);

	/**
	 * @brief Finds items in the cargo hold of a player. Unlike Hk::Player::CountCargo, this includes those that belong to a mission.
	 * @param client The player.
	 * @param good The kind of item.
	 * @return The items, without those that are mounted.
	 */
	std::vector<CargoInfo> FindCargo(ClientId client, uint good);

	/**
	 * @brief Finds something that a mission has created.
	 * @param mission The mission.
	 * @param id Its ID in space.
	 * @return Its name and what the mission knows about it, or null if it is not from this mission.
	 */
	std::pair<const uint, SpaceObject>* FindCreatedObject(Mission& mission, uint id);

	/**
	 * @brief Gives a label to somebody. A player who had none gets into the mission with it.
	 * @param mission The mission.
	 * @param member The player or the object.
	 * @param label The label.
	 */
	void AddLabel(Mission& mission, const Member& member, uint label);

	/**
	 * @brief Takes a label from somebody. A player who has none then leaves the mission.
	 * @param mission The mission.
	 * @param member The player or the object.
	 * @param label The label.
	 */
	void RemoveLabel(Mission& mission, const Member& member, uint label);

	/**
	 * @brief Lets a player leave the mission. They lose everything that it has given to them, for example marks and mission cargo.
	 * @param mission The mission.
	 * @param client The player.
	 */
	void RemovePlayer(Mission& mission, ClientId client);

	/**
	 * @brief Lets a mission forget an object that does not exist any more.
	 * @param mission The mission.
	 * @param object The object.
	 */
	void RemoveObject(Mission& mission, uint object);
} // namespace Plugins::Missions
