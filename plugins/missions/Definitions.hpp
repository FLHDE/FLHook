#pragma once
#include "Events.hpp"

#include <functional>
#include <list>
#include <set>

/** @brief What is in the mission files. */
namespace Plugins::Missions
{
	struct Mission;
	struct ActiveTrigger;

	// Checks whether the condition of a trigger is met. The result is who has met it, which can be nobody, or nothing if it is not met.
	using Condition = std::function<std::optional<Member>(const Mission& mission, ActiveTrigger& trigger, const Event& event)>;

	// Something that a trigger does. The activator is who has met the condition.
	using Action = std::function<void(Mission& mission, const Member& activator)>;

	/** @brief A place in space. */
	struct Place final
	{
		uint system = 0;
		Vector position {};
		Vector rotation {};
	};

	/** @brief A solar of a mission. */
	struct SolarDefinition final
	{
		std::string nickname;
		uint text = 0; // its name
		Place place;
		uint archetype = 0;
		uint loadout = 0;
		int hitPoints = -1; // -1 is all
		uint base = 0;
		std::string faction;
		std::string pilot;
		uint voice = 0;
		Costume costume {};
		std::vector<uint> labels;
	};

	/** @brief A kind of NPC. */
	struct ShipDefinition final
	{
		uint archetype = 0;
		uint loadout = 0;
		std::string stateGraph = "FIGHTER";
		std::string pilot;
		int level = 1;
	};

	/** @brief An NPC of a mission. */
	struct NpcDefinition final
	{
		uint text = 0; // its name. 0 is a random one.
		bool hasNameOfShip = false;
		Place place;
		uint ship = 0; // the name of the ShipDefinition
		std::string faction;
		uint voice = 0;
		Costume costume {};
		int hitPoints = -1; // -1 is all
		std::string job;
		uint origin = 0; // from where it launches
		std::vector<uint> labels;
	};

	/** @brief NPCs of a mission that fly together. */
	struct FormationDefinition final
	{
		uint formation = 0;
		std::vector<uint> ships;
		std::optional<Place> place; // Without one, it is where its first ship is. Only this one's system counts.
	};

	/** @brief Somebody who talks on the radio without being in space. */
	struct Speaker final
	{
		uint voice = 0;
		uint text = 0; // the name
		Costume costume {};
	};

	/** @brief A message on the radio. */
	struct Comm final
	{
		uint name = 0;
		uint receiver = 0;
		uint sender = 0;                // a name, if there is no speaker
		std::optional<Speaker> speaker; // who is not in space
		std::vector<uint> lines;
		float delay = 0;
		bool isGlobal = false;
	};

	/** @brief How often a trigger can do something. */
	enum class Repetition
	{
		Off,
		Auto,
		Manual
	};

	/** @brief A trigger. */
	struct Trigger final
	{
		std::string nickname;
		bool isActiveAtStart = false;
		Repetition repetition = Repetition::Off;
		Condition condition; // is empty if the file has a mistake there, and never met then
		std::vector<Action> actions;
	};

	// Checks whether a ship has done what it was told to.
	using IsDone = std::function<bool(const Mission& mission, uint ship)>;

	// Gives an order to a ship. Without a result, the next order follows at once.
	using Order = std::function<IsDone(Mission& mission, uint ship)>;

	/** @brief When a mission is offered again after it is over. */
	enum class Reoffer
	{
		Never,
		Always,
		OnFail,
		OnSuccess
	};

	/** @brief How a mission is offered on the mission boards of bases. */
	struct Offer final
	{
		uint type = 0; // the icon
		uint system = 0;
		std::string faction;
		uint title = 0;
		uint description = 0;
		uint reward = 0; // only for the text
		std::set<uint> ships;
		std::set<uint> bases;
		Reoffer reoffer = Reoffer::Never;
		float reofferDelay = 0;
	};

	/** @brief A mission as it is in its file. */
	struct Definition final
	{
		std::string nickname;
		bool startsAtOnce = false;
		Offer offer;
		std::map<uint, SolarDefinition> solars;
		std::map<uint, ShipDefinition> ships;
		std::map<uint, NpcDefinition> npcs;
		std::map<uint, FormationDefinition> formations;
		std::map<uint, std::vector<Order>> orders;
		std::map<uint, std::vector<Comm>> dialogs;
		std::map<uint, Trigger> triggers;
		std::vector<uint> triggersInOrder;

		/**
		 * @brief Checks whether players can take the mission at a base.
		 * @return True if that is the case.
		 */
		bool IsOffered() const { return offer.type && !offer.bases.empty(); }
	};

	/**
	 * @brief Reads all mission files.
	 * @param folder The folder.
	 * @return The missions.
	 */
	std::list<Definition> ReadMissions(const std::string& folder);

	/**
	 * @brief Finds a mission in the files.
	 * @param name Its name.
	 * @return The mission, or null if there is none.
	 */
	const Definition* FindDefinition(uint name);

	/**
	 * @brief Finds the definition of a kind of NPC.
	 * @param definition The mission.
	 * @param name The name.
	 * @return The kind of NPC in the mission or in the game, or null if there is none.
	 */
	const ShipDefinition* FindShipDefinition(const Definition& definition, uint name);
} // namespace Plugins::Missions
