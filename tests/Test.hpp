#pragma once

#include "Global.hpp"
#include "FakeNetwork.hpp"
#include "Hooks/Interface.hpp"

#include <doctest/doctest.h>

/** @brief Lets doctest show texts when a test fails. */
template<>
struct doctest::StringMaker<std::wstring>
{
	/**
	 * @brief Converts a text for the output.
	 * @param text The text.
	 * @return The text in quotation marks.
	 */
	static String convert(const std::wstring& text) { return ('"' + ToNarrow(text) + '"').c_str(); }
};

using Lines = std::vector<std::wstring>;

/**
 * @brief Finds what FLHook has written to its console since the last time.
 * @return The lines.
 */
std::vector<std::string> TakeConsole();

/**
 * @brief Lets the server run as if some time had passed. Ships fly on, and FLHook does what it only does after a while.
 * @param seconds The time in seconds.
 */
void Wait(uint seconds);

/**
 * @brief Puts the clock of FLHook forward. The server does not run in this time, so no timer is called before the next thing that a player does.
 * @param seconds The time in seconds.
 */
void SkipTime(uint seconds);

/**
 * @brief Stands in for FLWatcher.
 * @param isWatched Whether it runs. It does unless a test changes that.
 */
void WatchServer(bool isWatched);

/**
 * @brief Runs an admin command.
 * @param command The command.
 * @return The answer.
 */
Lines RunAsAdmin(const std::wstring& command);

/**
 * @brief Runs an admin command for a program on the admin socket.
 * @param command The command.
 * @return The answer.
 */
Lines RunAsProgram(const std::wstring& command);

/**
 * @brief Finds the server. The hooks of FLHook are in the table of virtual functions, so the call has to go through it.
 * @return The server.
 */
IServerImpl& GetServer();

/** @brief Somebody who plays on the server, in a new account with a new character. They leave at the end of the test. */
struct Player
{
	uint client;
	const std::wstring name;
	const std::wstring account;

	/**
	 * @brief Connects a new player to the server, and selects their character.
	 * @param name The name of the character.
	 */
	explicit Player(const std::wstring& name);
	~Player();
	Player(const Player&) = delete;
	Player& operator=(const Player&) = delete;

	/**
	 * @brief Plays with a character. A new one is on Planet Manhattan.
	 * @param character The name of the character.
	 */
	void Select(const std::wstring& character) const;

	/** @brief Leaves the game to select another character. */
	void GoToCharacterList() const;

	/**
	 * @brief Adds another character to the account.
	 * @param character The name of the character.
	 */
	void CreateCharacter(const std::wstring& character) const;

	/** @brief Undocks. */
	void Launch() const;

	/**
	 * @brief Arrives at a base to which the server has moved the player. The game does this when the server tells it to.
	 * @param base The nickname of the base.
	 */
	void Land(const std::string& base) const;

	/** @brief Tells the server where the ship is. The game does this all the time. */
	void SendPosition() const;

	/**
	 * @brief Flies to another place.
	 * @param position The place.
	 * @param rotation Where the ship looks to.
	 */
	void SendPosition(const Vector& position, const Matrix& rotation) const;

	/**
	 * @brief Selects the ship of another player.
	 * @param other The other player.
	 */
	void Target(const Player& other) const;

	/**
	 * @brief Selects something in space.
	 * @param object The object.
	 */
	void Target(uint object) const;

	/**
	 * @brief Buys goods on the base.
	 * @param good The nickname of the good.
	 * @param count How many.
	 * @return What the player can read then.
	 */
	Lines Buy(const std::string& good, int count) const;

	/**
	 * @brief Sells goods on the base.
	 * @param good The nickname of the good.
	 * @param count How many.
	 * @return What the player can read then.
	 */
	Lines Sell(const std::string& good, int count) const;

	/**
	 * @brief Asks for permission to dock at an object in space.
	 * @param object The nickname of the object.
	 * @return What the player can read then.
	 */
	Lines AskToDock(const std::string& object) const;

	/**
	 * @brief Does not want to dock after all.
	 * @return What the player can read then.
	 */
	Lines CancelDocking() const;

	/**
	 * @brief Hits the hull of a ship. If the damage is higher than what is left of it, the ship is destroyed.
	 * @param ship The ship.
	 * @param damage The damage.
	 * @return What the server has written down.
	 */
	DamageList Shoot(uint ship, float damage) const;

	/**
	 * @brief Joins the group of another player.
	 * @param other The other player.
	 */
	void JoinGroup(const Player& other) const;

	/** @brief Leaves the server. */
	void Leave() const;

	/** @brief Connects to the server again, after they have left or were kicked. They still have to select a character. */
	void ComeBack();

	/**
	 * @brief Writes in the chat.
	 * @param text What the player types.
	 * @param to Who it is for.
	 * @return What the player can read then.
	 */
	Lines Say(const std::wstring& text, uint to = SpecialChatIds::SYSTEM) const;

	/**
	 * @brief Finds what was in the chat since the last time.
	 * @return The lines.
	 */
	Lines Read() const;
};

/**
 * @brief Checks whether a player is on the server.
 * @param player The player.
 * @return True if that is the case.
 */
bool IsOnline(const Player& player);

/**
 * @brief Finds the ship of a player.
 * @param player The player.
 * @return The ship.
 */
uint GetShip(const Player& player);

/**
 * @brief Finds the credits of a player.
 * @param player The player.
 * @return The number of credits.
 */
uint GetCash(const Player& player);

/**
 * @brief Finds how much of the hull of a ship is left.
 * @param ship The ship.
 * @return The hit points. The ships in the world of the tests have 1000.
 */
float GetHull(uint ship);

/**
 * @brief Creates a ship of a faction in New York.
 * @param faction The nickname of the faction.
 * @param ship The nickname of the ship. li_elite has three times the mass, and li_freighter has twice the mass and can have a shield.
 * @param loadout The nickname of its equipment.
 * @return The ID of the ship.
 */
uint CreateNpc(const std::string& faction, const std::string& ship = "ge_fighter", const std::string& loadout = "MP_ge_fighter");

/**
 * @brief Finds the object that the server has for a ship.
 * @param ship The ship.
 * @return The object.
 */
IObjInspectImpl* GetInspect(uint ship);

/** @brief Finds what gets into space from now on. What other tests have left there can disappear at any time, so it does not count. */
class NewLoot
{
	std::set<uint> old_;

  public:
	NewLoot();

	/**
	 * @brief Counts the items.
	 * @return How many there are of each.
	 */
	std::map<uint, uint> Count() const;
};

/** @brief Finds the ships and solars that appear from now on. What other tests have left in space does not count. */
class NewObjects
{
	std::set<uint> old_;

  public:
	NewObjects();

	/**
	 * @brief Finds the new ones that still exist.
	 * @return Their IDs.
	 */
	std::vector<uint> Get() const;
};

/**
 * @brief Counts what the server has sent to a player about some things since the last time.
 * @param player The player.
 * @param nicknames The nicknames of the things, for example a sound. Only packets with all of them count.
 * @return The number of packets.
 */
int CountPackets(const Player& player, const std::vector<std::string>& nicknames);

/**
 * @brief Counts the ships or the solars in all systems. Those that were destroyed exist for a while longer, but don't count.
 * @param kind What is counted.
 * @return The number.
 */
int CountObjects(CObject::Class kind);

/**
 * @brief Calls the function that the server has at an address for this class of objects. FLHook replaces some of these functions in the tables of the classes.
 * @param address The address in the table.
 * @param object The object.
 * @param arguments The arguments of the function.
 * @return What the function returns.
 */
template<typename... Arguments>
int CallInTable(DWORD address, const IObjInspectImpl* object, Arguments... arguments)
{
	const char* table = *reinterpret_cast<const char* const*>(object);
	return CallVirtual<int>(SRV_ADDR(address) - table, object, arguments...);
}

/**
 * @brief Destroys the ship of a player, without anyone who has shot at it.
 * @param player The player.
 * @param cause With what it is destroyed.
 */
void DestroyShip(const Player& player, DamageCause cause);

/** @brief Loads a plugin like the server does. Settings that the test does not give have their defaults. The plugin is unloaded at the end of the test. */
class LoadedPlugin
{
	std::string name_;

  public:
	/**
	 * @brief Loads a plugin.
	 * @param name The name of its file.
	 * @param settings What is in its file with settings. If it is empty, the plugin has its default settings.
	 */
	explicit LoadedPlugin(const std::string& name, const std::string& settings = "");

	/**
	 * @brief Changes the settings, and lets the plugin read them again.
	 * @param settings What is in its file with settings then.
	 * @return The answer to the admin command.
	 */
	Lines ChangeSettings(const std::string& settings) const;
	~LoadedPlugin();
	LoadedPlugin(const LoadedPlugin&) = delete;
	LoadedPlugin& operator=(const LoadedPlugin&) = delete;
};
