#pragma once

#include <FLHook.hpp>

namespace Plugins::Carrier
{
	/** @brief A ship that can take others on board. */
	struct CarrierShip final : Reflectable
	{
		std::string ship = "li_freighter";
		SETTING(ship, "The ship.", Pick(GameList::Ships), NotBlank());

		uint slots = 2;
		SETTING(slots, "How many ships there is room for.", Min(1));

		std::string interior = "li01_03_base";
		SETTING(interior, "The base where players are while they are on board. All ships of this kind have the same one.", Pick(GameList::Bases), NotBlank());

		Vector dockPosition = {0, -50, 0};
		SETTING(dockPosition, "Where others dock and leave, in metres from the middle of the ship. x is to the right, y is up, and z is to the back.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/carrier.json"; }

		std::vector<CarrierShip> ships;
		SETTING(ships, "The ships that can take others on board.");

		std::vector<std::string> tooLargeShips;
		SETTING(tooLargeShips, "Ships that are too large to dock at another one. Those that can take others on board always are.", Pick(GameList::Ships));

		float dockDistance = 100;
		SETTING(dockDistance, "How far away from the dock position somebody can be to dock, in metres.", Min(0));

		bool onlyGroup = true;
		SETTING(onlyGroup, "Players can only dock at ships of their own group.");
	};

	/** @brief Where a passenger is. */
	enum class Place
	{
		OnBoard,
		Leaving, // in space, but not yet at the ship that they come from
		Outside,
	};

	/** @brief A player who has docked at the ship of another one. They come back there when they die, until they dock somewhere else. */
	struct Passenger final : Reflectable
	{
		std::wstring name;
		SETTING(name);
		std::wstring carrier; // the player with the ship, or empty if the passenger doesn't get back to it any more
		SETTING(carrier);
		std::string interior;
		SETTING(interior);
		Place place = Place::OnBoard;
		SETTING(place);

		// Where they get to if the ship is not there. This is the last base of the ship, or where they have docked at it if it was at none since.
		std::string base;
		SETTING(base);
		std::string system;
		SETTING(system);
		Vector position = {0, 0, 0};
		SETTING(position);
		Vector rotation = {0, 0, 0}; // in degrees
		SETTING(rotation);
	};

	/** @brief All passengers, also those who are not online. They have their own file, because the server can be restarted while somebody is on board. */
	struct PassengerList final : Reflectable
	{
		std::string File() override
		{
			char path[MAX_PATH];
			GetUserDataPath(path);
			return std::string(path) + "\\Passengers.json";
		}

		std::vector<Passenger> passengers;
		SETTING(passengers);
	};

	/** @brief A jump gate or a jump hole. */
	struct Jump final
	{
		uint object = 0;
		uint from = 0;
		uint to = 0;
	};

	/** @brief Where a passenger wants to go. */
	struct Destination final
	{
		uint base = 0; // or 0, if it is in space
		uint system = 0;
		Vector position {};
		Matrix rotation {};
		std::wstring problem; // why they can't get there now
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;

		PassengerList list;
		std::vector<Jump> jumps;                          // of all systems, as soon as somebody needs them
		std::array<bool, MAX_CLIENT_ID + 1> isJumping {}; // through a jump gate or a jump hole
		std::array<bool, MAX_CLIENT_ID + 1> isWaiting {}; // until they can get to the ship
	};
} // namespace Plugins::Carrier
