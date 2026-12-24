#pragma once
#include "Global.hpp"

struct GameListItem
{
	std::string nickname;
	std::wstring name; // what players see, if it has a name
};

//! The nicknames in the files of the game. The game itself only keeps their hashes.
class GameLists
{
	std::array<std::vector<GameListItem>, magic_enum::enum_count<GameList>()> lists_;

	std::vector<GameListItem>& Get(GameList list) { return lists_[static_cast<size_t>(list)]; }
	void ReadFile(const std::string& path, GameList list, std::initializer_list<const char*> headers);
	void ReadSystem(const std::string& path);
	void ReadSystems(const std::string& folder);
	void ReadFiles();
	void Finish();

  public:
	//! This takes some time, so it is only for the start of the server.
	static std::shared_ptr<const GameLists> Read();

	const std::vector<GameListItem>& Get(GameList list) const { return lists_[static_cast<size_t>(list)]; }
};
