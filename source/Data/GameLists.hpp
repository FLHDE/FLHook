#pragma once
#include "Global.hpp"

/** @brief Something that can be chosen. */
struct GameListItem
{
	std::string nickname;
	std::wstring name; // what players see, if it has a name
	uint id = 0;       // the hash of the nickname
};

/** @brief The nicknames in the files of the game. The game itself only keeps their hashes. */
class GameLists
{
	std::array<std::vector<GameListItem>, magic_enum::enum_count<GameList>()> lists_;

	/**
	 * @brief The things of one kind.
	 * @param list Which kind.
	 * @return The list, which can be changed.
	 */
	std::vector<GameListItem>& Get(GameList list) { return lists_[static_cast<size_t>(list)]; }

	/**
	 * @brief Reads the things in a file of the game.
	 * @param path The path of the file.
	 * @param list Which kind of things it contains.
	 * @param headers The sections to read. If there are none, all sections are read.
	 */
	void ReadFile(const std::string& path, GameList list, std::initializer_list<const char*> headers);

	/**
	 * @brief Reads the file of a system, which has many zones and objects. Only those with asteroids and those that lead to another system are something to
	 * choose.
	 * @param path The path of the file.
	 */
	void ReadSystem(const std::string& path);

	/**
	 * @brief Reads the files of all systems.
	 * @param folder The folder with the data of the game.
	 */
	void ReadSystems(const std::string& folder);

	/** @brief Reads all files that are in freelancer.ini. */
	void ReadFiles();

	/** @brief Finds the names that are missing, sorts the lists, removes what is there twice and calculates the hashes. */
	void Finish();

  public:
	/**
	 * @brief Reads all lists. This takes some time, so it is only for the start of the server.
	 * @return The lists.
	 */
	static std::shared_ptr<const GameLists> Read();

	/**
	 * @brief The things of one kind.
	 * @param list Which kind.
	 * @return The list, sorted by nickname.
	 */
	const std::vector<GameListItem>& Get(GameList list) const { return lists_[static_cast<size_t>(list)]; }
};
