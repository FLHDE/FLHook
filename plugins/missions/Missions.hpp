#pragma once
#include <FLHook.hpp>

#include <deque>
#include <functional>
#include <list>
#include <set>

/**
 * @brief Missions that server owners write in ini files. What happens is always the same: The hooks only write down events. Once per update of the server,
 * all active triggers get to see them, and a trigger whose condition is met executes its actions. So nothing of a mission happens in the middle of a
 * function of the game.
 */
namespace Plugins::Missions
{
	struct Mission;
	struct ActiveTrigger;

	// Names that have a special meaning in mission files. All names are the IDs of their nicknames, so it does not matter if they are upper or lower case.
	extern const uint ACTIVATOR; // who has met the condition of the trigger
	extern const uint STRANGER;  // any player who is not in the mission
	extern const uint ANYBODY;   // any player who is in the mission
	extern const uint ALL;       // all labels of players

	/** @brief A player, or something in space. */
	struct Member final
	{
		bool isPlayer = false;
		uint id = 0; // the client ID of the player, or the ID of the object in space. 0 is nobody.

		auto operator<=>(const Member&) const = default;
	};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Events
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief What has happened. */
	enum class EventType
	{
		Check, // Nothing. This comes regularly for conditions that wait until something is the case.
		BaseEnter,
		BaseExit,
		SpaceEnter,
		SpaceExit,
		LaunchComplete,
		JumpInComplete,
		JoinGroup,
		LeaveGroup,
		LeaveMission,
		LeaveServer,
		Destroyed,
		Hit,
		Repaired,
		CommComplete,
		DialogClosed
	};

	/** @brief How it has happened. */
	enum class Way
	{
		Any,
		Jump,
		Launch,
		Spawn,
		Dock,
		Explode,
		Vanish
	};

	/** @brief What was hit, or by what. */
	enum class HitKind
	{
		Any,
		Hull,
		Shield,
		Projectile,
		Explosion
	};

	/** @brief Something that has happened, and that a trigger can wait for. */
	struct Event final
	{
		EventType type = EventType::Check;
		Member who;       // to whom it has happened
		Member by;        // who has done it
		uint place = 0;   // the base, the system or the message on the radio that it is about
		uint button = 0;  // that was clicked in a dialog
		uint mission = 0; // the number of the mission, if it only concerns this one
		Way way = Way::Any;
		HitKind surface = HitKind::Any;
		HitKind weapon = HitKind::Any;
		std::optional<float> health; // of the hull after a hit or a repair, from 0 to 1. Without a value, something else was hit.
		std::vector<uint> others;    // the other players of the group, or the labels that somebody had
	};

	// Checks whether the condition of a trigger is met. The result is who has met it, which can be nobody, or nothing if it is not met.
	using Condition = std::function<std::optional<Member>(const Mission& mission, ActiveTrigger& trigger, const Event& event)>;

	// Something that a trigger does. The activator is who has met the condition.
	using Action = std::function<void(Mission& mission, const Member& activator)>;

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What is in the mission files
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

	// Names with a weight for each. One of them is chosen.
	using Choice = std::vector<std::pair<uint, float>>;

	/** @brief Something like "position = 1, 2, 3" in a mission file. */
	struct Line final
	{
		int number = 0;
		std::string key;  // in lower case
		std::string text; // everything after the =
		std::vector<std::string> values;
	};

	/** @brief The parts of a mission that others use by their names. */
	enum class Part
	{
		Trigger,
		Solar,
		Npc,
		Formation,
		Orders,
		Dialog
	};

	/** @brief What is written down while a mission file is read. */
	struct Notes final
	{
		/** @brief A name that something in the mission has to have. */
		struct Reference final
		{
			int line = 0;
			Part part = Part::Trigger;
			std::string name;
		};

		std::vector<std::string> mistakes;
		std::vector<Reference> references; // that are checked at the end of the mission

		/**
		 * @brief Writes down a mistake.
		 * @param line The number of the line.
		 * @param text What is wrong.
		 */
		void AddMistake(int line, const std::string& text) { mistakes.push_back(std::format("line {}: {}", line, text)); }
	};

	/**
	 * @brief Reads the values of a line, one after the other. A mistake is written down for the admins, and the value is the default then.
	 */
	class Values final
	{
		const Line& line_;
		Notes& notes_;
		size_t next_ = 0;

		/**
		 * @brief Reads one of several words.
		 * @param words The words in lower case.
		 * @return The position of the word, or nothing if there is no value.
		 */
		std::optional<size_t> ReadWord(const std::vector<std::string_view>& words);

	  public:
		/**
		 * @brief Begins to read a line.
		 * @param line The line.
		 * @param notes Receives the mistakes.
		 */
		Values(const Line& line, Notes& notes) : line_(line), notes_(notes) {}

		/**
		 * @brief Writes down a mistake in this line.
		 * @param text What is wrong.
		 */
		void AddMistake(const std::string& text) const { notes_.AddMistake(line_.number, text); }

		/**
		 * @brief Checks something that has to exist in the game.
		 * @param exists Whether it does.
		 * @param what What it is.
		 * @param name Its nickname.
		 * @return The same as exists.
		 */
		bool Check(bool exists, const char* what, const std::string& name) const;

		/**
		 * @brief Checks whether there is another value.
		 * @return True if that is the case.
		 */
		bool HasMore() const;

		/**
		 * @brief Checks whether the next value is a number.
		 * @return True if that is the case.
		 */
		bool IsNumberNext() const;

		/**
		 * @brief Reads a text.
		 * @return The text. It is empty if there is none.
		 */
		std::string ReadText();

		/**
		 * @brief Reads everything that is left as one text, with its commas.
		 * @return The text.
		 */
		std::string ReadRest();

		/**
		 * @brief Reads a name that has to be there.
		 * @param what What it is the name of, for the message if it is missing.
		 * @return Its ID.
		 */
		uint ReadName(const char* what);

		/**
		 * @brief Reads the name of a part of the mission. It is a mistake if there is no such part.
		 * @param part What it is the name of.
		 * @return Its ID.
		 */
		uint ReadPart(Part part);

		/**
		 * @brief Reads the name of a list of orders.
		 * @return Its ID, or 0 if there is none or if it is "no_ol".
		 */
		uint ReadOrders();

		/**
		 * @brief Reads a name that can be left out.
		 * @return Its ID, or 0.
		 */
		uint ReadOptionalName();

		/**
		 * @brief Reads all names that are left.
		 * @return Their IDs.
		 */
		std::vector<uint> ReadNames();

		/**
		 * @brief Reads a number.
		 * @param standard What it is if there is none.
		 * @return The number.
		 */
		float ReadNumber(float standard = 0);

		/**
		 * @brief Reads a whole number.
		 * @param standard What it is if there is none.
		 * @return The number.
		 */
		int ReadInteger(int standard = 0);

		/**
		 * @brief Reads True or False.
		 * @param standard What it is if there is neither.
		 * @return The value.
		 */
		bool ReadFlag(bool standard = false);

		/**
		 * @brief Reads three numbers.
		 * @return The vector.
		 */
		Vector ReadVector();

		/**
		 * @brief Reads three numbers that can be left out.
		 * @return The vector, or nothing if there is no number.
		 */
		std::optional<Vector> ReadOptionalVector();

		/**
		 * @brief Reads the nickname of a system.
		 * @param isRequired Whether it is a mistake if there is none.
		 * @return The system, or 0 if there is none.
		 */
		uint ReadSystem(bool isRequired = false);

		/**
		 * @brief Reads the look of somebody: the head, the body and what they wear.
		 * @return The look.
		 */
		Costume ReadCostume();

		/**
		 * @brief Reads names of triggers, each with a weight or a probability.
		 * @param areInOtherMission Whether they belong to another mission.
		 * @return The names.
		 */
		Choice ReadTriggers(bool areInOtherMission = false);

		/**
		 * @brief Reads one of several words.
		 * @param words The words in lower case, with what they stand for.
		 * @param standard What it is if there is none.
		 * @return What the word stands for.
		 */
		template<typename T>
		T ReadOneOf(const std::vector<std::pair<std::string_view, T>>& words, T standard)
		{
			std::vector<std::string_view> names;
			for (const auto& [name, value] : words)
				names.push_back(name);
			const auto word = ReadWord(names);
			return word ? words[*word].second : standard;
		}
	};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Running missions
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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
		uint nextPlace = 0; // where the objective leads to now: a jump gate, or the system of the objective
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
	// The plugin
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/missions.json"; }

		std::string folder = "config/missions";
		SETTING(folder,
		    "The folder with the files of the missions. The page about this plugin in the guide tells what is in them. .reloadplugin missions reads them "
		    "again, and ends all missions.",
		    FilePath());

		bool showTriggers = false;
		SETTING(showTriggers, "Writes in the console what triggers do. This helps to write a mission.");
	};

	/** @brief What a player was doing when the plugin looked the last time. */
	struct PlayerState final
	{
		bool isOnline = false;
		uint base = 0;
		uint ship = 0;
		uint system = 0;
		uint group = 0;
		std::vector<uint> others; // in the group
		Way arrival = Way::Spawn; // how the player gets into space the next time
	};

	/** @brief How long something remains after all players have left. */
	struct LifeTime final
	{
		float total = 0;
		float left = 0;
		uint leader = 0; // of its formation. All of them disappear together.
	};

	/** @brief Who has attacked something last. */
	struct Attack final
	{
		Member attacker;
		bool isDeadly = false;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;

		bool mustLoad = false; // the files, at the next update of the server
		std::list<Definition> definitions;
		std::list<Mission> missions;
		uint lastMission = 100'000; // The game counts its own missions from 1

		std::deque<Event> events;
		mstime lastCheck = 0;
		std::array<PlayerState, MAX_CLIENT_ID + 1> players;
		std::set<uint> objects;             // of all running missions
		std::map<uint, Attack> attacks;     // on these objects, and on the ships of players
		std::map<uint, LifeTime> lifeTimes; // of objects of missions, also after the mission is over
		uint createdSolars = 0;

		std::map<const Definition*, mstime> offers; // on the boards, and since when they are there
		std::map<uint, uint> lastNumbers;           // the highest number that the game has given to a mission on the board of each base
	};

	extern const std::unique_ptr<Global> global;

	// Reading.cpp

	/**
	 * @brief Reads all mission files.
	 * @param folder The folder.
	 * @return The missions.
	 */
	std::list<Definition> ReadMissions(const std::string& folder);

	// GameFiles.cpp

	/** @brief Reads the files of the game that the functions below need, if this has not happened yet. */
	void ReadGameFiles();

	/** @brief What the names, the voices and the looks of the pilots of a faction are. */
	struct Pilots final
	{
		std::vector<uint> voicesOfMen;
		std::vector<uint> voicesOfWomen;
		std::vector<Costume> men;
		std::vector<Costume> women;
		int nameOfLargeShips = 0;       // comes before the name of each large ship
		std::pair<int, int> largeShips; // the first and the last text
		std::pair<int, int> namesOfMen;
		std::pair<int, int> namesOfWomen;
		std::pair<int, int> lastNames;
	};

	/**
	 * @brief Finds the places of the ships in a formation of the game.
	 * @param formation The formation.
	 * @return The places. The first one is that of the leader. There are none if there is no such formation.
	 */
	const std::vector<Vector>& GetFormation(uint formation);

	/**
	 * @brief Finds a kind of NPC of the game.
	 * @param name Its name.
	 * @return The kind of NPC, or null if there is none.
	 */
	const ShipDefinition* GetShipOfGame(uint name);

	/**
	 * @brief Finds out what the pilots of a faction are like.
	 * @param faction The nickname of the faction.
	 * @return The pilots.
	 */
	const Pilots& GetPilots(const std::string& faction);

	/**
	 * @brief Changes the reputation of a player with a faction, and with its friends and enemies as well.
	 * @param client The player.
	 * @param faction The nickname of the faction.
	 * @param change How much it changes.
	 */
	void ChangeReputation(ClientId client, const std::string& faction, float change);

	/**
	 * @brief Finds how much an event changes the reputation with a faction in the game.
	 * @param faction The nickname of the faction.
	 * @param event The event, for example object_destruction.
	 * @return The change.
	 */
	float GetReputationChange(const std::string& faction, const std::string& event);

	// Conditions.cpp

	/**
	 * @brief Reads the button of a dialog.
	 * @param values The values.
	 * @return The button.
	 */
	uint ReadButton(Values& values);

	/**
	 * @brief Reads a condition.
	 * @param name Its name in lower case, without the "cnd_".
	 * @param values Its values.
	 * @return The condition. It is empty if there is a mistake.
	 */
	Condition ReadCondition(const std::string& name, Values& values);

	// Actions.cpp

	/**
	 * @brief Reads an action.
	 * @param name Its name in lower case, without the "act_".
	 * @param values Its values.
	 * @return The action. It is empty if there is a mistake.
	 */
	Action ReadAction(const std::string& name, Values& values);

	// Members.cpp

	/**
	 * @brief Finds the ship of a player, or the object itself.
	 * @param member The player or the object.
	 * @return The object in space, or 0 if it does not exist or the player has no ship.
	 */
	uint GetSpaceId(const Member& member);

	/**
	 * @brief Checks whether something in space exists.
	 * @param object The object.
	 * @return True if that is the case.
	 */
	bool Exists(uint object);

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

	// Engine.cpp

	/**
	 * @brief Finds a mission in the files.
	 * @param name Its name.
	 * @return The mission, or null if there is none.
	 */
	const Definition* FindDefinition(uint name);

	/**
	 * @brief Finds a running mission.
	 * @param name Its name.
	 * @return The mission, or null if it is not running.
	 */
	Mission* FindMission(uint name);

	/**
	 * @brief Writes down that something has happened. The triggers get to know it at the next update of the server.
	 * @param event What has happened.
	 */
	void Raise(Event event);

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

	// Spawning.cpp

	/**
	 * @brief Creates a solar of a mission.
	 * @param mission The mission.
	 * @param name Its name.
	 * @param position Where it is, if this is not the place in the mission file.
	 * @param rotation How it is turned, if this is not what is in the mission file.
	 */
	void SpawnSolar(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation);

	/**
	 * @brief Creates an NPC of a mission.
	 * @param mission The mission.
	 * @param name Its name.
	 * @param position Where it is, if this is not the place in the mission file.
	 * @param rotation How it is turned, if this is not what is in the mission file.
	 * @return The ship, or 0 if it is not possible.
	 */
	uint SpawnShip(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation);

	/**
	 * @brief Creates the NPCs of a formation.
	 * @param mission The mission.
	 * @param name The name of the formation in the mission.
	 * @param position Where it is, if this is not the place in the mission file.
	 * @param rotation How it is turned, if this is not what is in the mission file.
	 * @return The ship of the leader, or 0 if it is not possible.
	 */
	uint SpawnFormation(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation);

	/**
	 * @brief Lets NPCs fly together.
	 * @param mission The mission.
	 * @param formation The formation of the game.
	 * @param names The names of the NPCs. The first one is the leader.
	 */
	void FormUp(Mission& mission, uint formation, const std::vector<uint>& names);

	/**
	 * @brief Lets an NPC leave its formation. If it is the leader, this is the end of the formation.
	 * @param mission The mission.
	 * @param ship The ship of the NPC.
	 */
	void BreakFormation(Mission& mission, uint ship);

	/**
	 * @brief Decides how long an object remains after all players have left.
	 * @param object The object.
	 * @param seconds The time in seconds. A negative one means forever.
	 */
	void SetLifeTime(uint object, float seconds);

	/** @brief Called every second. Lets objects disappear whose life time is over. */
	void CountLifeTimes();

	/**
	 * @brief Finds the definition of a kind of NPC.
	 * @param definition The mission.
	 * @param name The name.
	 * @return The kind of NPC in the mission or in the game, or null if there is none.
	 */
	const ShipDefinition* FindShipDefinition(const Definition& definition, uint name);

	// Orders.cpp

	/**
	 * @brief Reads an order for NPCs.
	 * @param name Its name in lower case.
	 * @param values Its values.
	 * @return The order. It is empty if there is a mistake.
	 */
	Order ReadOrder(const std::string& name, Values& values);

	/**
	 * @brief Gives a list of orders to an NPC. It forgets the ones that it had.
	 * @param mission The mission.
	 * @param ship The ship of the NPC.
	 * @param orders The name of the list. With 0, the NPC does what it wants.
	 */
	void GiveOrders(Mission& mission, uint ship, uint orders);

	/**
	 * @brief Gives the next orders to all NPCs that have done the last ones.
	 * @param mission The mission.
	 */
	void ContinueOrders(Mission& mission);

	// Radio.cpp

	/**
	 * @brief Reads a message on the radio from somebody in space.
	 * @param values The values.
	 * @return The message.
	 */
	Comm ReadComm(Values& values);

	/**
	 * @brief Reads a message on the radio from somebody who is not in space.
	 * @param values The values.
	 * @return The message.
	 */
	Comm ReadEtherComm(Values& values);

	/**
	 * @brief Lets somebody say something on the radio.
	 * @param mission The mission.
	 * @param comm What they say.
	 * @param activator Who has met the condition.
	 */
	void SendComm(Mission& mission, const Comm& comm, const Member& activator);

	/**
	 * @brief Starts a dialog.
	 * @param mission The mission.
	 * @param name The name of the dialog.
	 * @param activator Who has met the condition.
	 */
	void StartDialog(Mission& mission, uint name, const Member& activator);

	/**
	 * @brief Lets dialogs go on after a message is over, and ends messages that nobody has heard.
	 * @param mission The mission.
	 * @param completed The name of the message that is over, or 0.
	 */
	void ContinueDialogs(Mission& mission, uint completed);

	// Waypoints.cpp

	/**
	 * @brief Creates a text for the players.
	 * @param text The number of the text.
	 * @return The text.
	 */
	FmtStr CreateText(uint text);

	/**
	 * @brief Shows a player what to do and where to fly to.
	 * @param mission The mission.
	 * @param client The player.
	 * @param objective What they have to do.
	 */
	void SetObjective(Mission& mission, ClientId client, const Objective& objective);

	/**
	 * @brief Takes the objective from a player.
	 * @param mission The mission.
	 * @param client The player.
	 */
	void ClearObjective(const Mission& mission, ClientId client);

	/**
	 * @brief Shows players the next part of the way after they have got to another system.
	 * @param mission The mission.
	 */
	void UpdateObjectives(Mission& mission);

	/**
	 * @brief Sets the waypoints of a player, like the player can do it on the map.
	 * @param mission The mission.
	 * @param client The player.
	 * @param target Where the player should fly to. Without a system, the waypoints are removed.
	 */
	void SetWaypoints(const Mission& mission, ClientId client, const Objective& target);

	// MissionBoard.cpp

	/**
	 * @brief Offers a mission on the boards of its bases.
	 * @param definition The mission.
	 * @param delay After how many seconds it is there.
	 */
	void OfferMission(const Definition& definition, float delay = 0);

	/**
	 * @brief Offers a mission again after it is over, if it should be.
	 * @param mission The mission.
	 */
	void OfferAgain(const Mission& mission);

	/**
	 * @brief Called when the server has sent a mission of the game for the mission board. Finds the numbers that are in use.
	 * @param client The player.
	 * @param offer The mission.
	 * @param size The size of the data.
	 */
	void AfterSendOffer(ClientId& client, void*& offer, uint& size);

	/**
	 * @brief Called before the list of a mission board is complete. Adds our missions to it.
	 * @param client The player.
	 * @param base The base.
	 */
	void CompleteBoard(ClientId& client, uint& base);

	/**
	 * @brief Called when a player answers to an offer.
	 * @param number The number of the mission on the board.
	 * @param origin Where the offer comes from.
	 * @param isAccepted Whether they accept it.
	 * @param client The player.
	 */
	void MissionResponse(uint& number, ulong& origin, bool& isAccepted, ClientId& client);

	/**
	 * @brief Called when a player gives up their mission.
	 * @param client The player.
	 * @param mission The number of the mission.
	 */
	void AbortMission(ClientId& client, uint& mission);
} // namespace Plugins::Missions
