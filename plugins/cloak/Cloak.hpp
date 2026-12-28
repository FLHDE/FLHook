#pragma once

#include <FLHook.hpp>

namespace Plugins::Cloak
{
	/** @brief A cloaking device, and who can use it. */
	struct Device final : Reflectable
	{
		std::string item = "cloak_fighter";
		SETTING(item,
		    "What players need to cloak, mounted on the ship or in the cargo hold. If this is the cloaking device itself, it has to be mounted. If this is "
		    "empty, "
		    "everybody can cloak.",
		    Pick(GameList::Equipment));

		std::vector<std::string> ships;
		SETTING(ships, "The ships that can cloak with it. If there are none here, all ships can.", Pick(GameList::Ships));

		std::string device = "cloak_fighter";
		SETTING(device,
		    "The cloaking device of the game that hides the ship. The plugin puts it on the ship while it is in space. How long it needs and what it looks "
		    "like is in "
		    "the files of the game.",
		    Title("Cloaking device"), Pick(GameList::Equipment), NotBlank());

		std::string hardpoint = "HpCloak01";
		SETTING(hardpoint, "The place on the ship for the cloaking device. All ships of the game that players can buy have this one.", NotBlank());

		std::string fuel;
		SETTING(fuel, "What is used up while the ship is cloaked. If this is empty, it needs no fuel.", Pick(GameList::Goods));

		uint fuelSeconds = 10;
		SETTING(fuelSeconds, "How long one unit of the fuel lasts, in seconds.", Min(1));

		uint cooldown = 10;
		SETTING(cooldown, "How long it takes until a ship can cloak again after it has become visible, in seconds.");

		bool usesEnergy = false;
		SETTING(usesEnergy,
		    "The energy of the ship doesn't recharge while it is cloaked, and the item is fired all the time if it is a weapon. The ship becomes visible when "
		    "there is "
		    "nearly no energy left.");

		std::string cloakFuse;
		SETTING(cloakFuse, "The name of a fuse from the files of the game that burns while the ship cloaks, for example for another effect.");

		std::string uncloakFuse;
		SETTING(uncloakFuse, "The name of a fuse that burns while the ship becomes visible.");
	};

	/** @brief A place where ships can't be cloaked. */
	struct Area final : Reflectable
	{
		std::string object;
		SETTING(object, "The nickname of an object in space that is in the middle of the area. If this is empty, the system and the position count.");

		std::string system = "li01";
		SETTING(system, "The system.", Pick(GameList::Systems));

		Vector position = {0, 0, 0};
		SETTING(position, "The middle of the area, in metres from the middle of the system. y is the height.");

		float radius = 1000;
		SETTING(radius, "How large the area is, in metres from its middle.", Min(0));
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/cloak.json"; }

		std::vector<Device> devices = {Device()};
		SETTING(devices, "The cloaking devices. A player gets the first one for which they have the item and the ship.");

		float gateDistance = 2000;
		SETTING(gateDistance, "Ships that come closer to a jump gate than this become visible, in metres. 0 is for never.", Min(0));

		float holeDistance = 1000;
		SETTING(holeDistance, "Ships that come closer to a jump hole than this become visible, in metres. 0 is for never.", Min(0));

		std::vector<Area> blockedAreas;
		SETTING(blockedAreas, "Other places where cloaking devices don't work.");

		bool disruptorsStopCloaks = true;
		SETTING(disruptorsStopCloaks, "Ships that are hit by a cruise disruptor become visible.");
	};

	/** @brief What a ship is doing. The names are those of the game, where a cloaking device needs some seconds for both ways. */
	enum class State
	{
		Visible,
		Cloaking,
		Cloaked,
		Uncloaking,
	};

	/** @brief The ship of a player. */
	struct Ship final
	{
		uint id = 0; // 0 if the ship has no cloaking device
		Device device;
		ushort cloak = 0;  // the cloaking device
		ushort weapon = 0; // the item, if it is a mounted weapon. Then the player can also cloak by switching it on in the list of weapons.
		std::string weaponHardpoint;
		State state = State::Visible;
		mstime changed = 0; // when the state has changed
		bool shouldBeCloaked = false;
		mstime fuelEnd = 0; // when the next unit of the fuel is needed
		mstime ready = 0;   // when it can cloak again
		bool isDocking = false;
		bool isPlayerInformed = false; // the game of the player believes that all cloaking devices are on
	};

	/** @brief Something near which ships can't be cloaked. */
	struct Place final
	{
		uint object = 0; // or 0
		uint system = 0;
		Vector position {};
		float radius = 0;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::array<Ship, MAX_CLIENT_ID + 1> ships;
		std::vector<Place> places;
		std::optional<std::vector<Place>> jumps; // the jump gates and jump holes, as soon as somebody cloaks
		mstime nextUpdate = 0;
	};
} // namespace Plugins::Cloak
