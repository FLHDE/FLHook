#pragma once

#include <FLHook/Data/CharacterFile.hpp>
#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <utility>
#include <variant>
#include <vector>

/** @brief An item of a player, in the cargo hold or mounted on the ship. */
struct CargoInfo
{
	uint id;
	int count;
	uint archId;
	float status;
	bool isMission;
	bool isMounted;
	CacheString hardpoint;
};

/** @brief A player in a group. */
struct GroupMember
{
	ClientId client;
	std::wstring character;
};

namespace Hk::Player
{
	/**
	 * @brief Adds a player to a group.
	 * @param client The player.
	 * @param groupId The group.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddToGroup(ClientId client, uint groupId);

	/**
	 * @brief Finds the group of a player.
	 * @param client The player.
	 * @return The ID of the group, or 0, or an error.
	 */
	DLL cpp::result<const uint, Error> GetGroupID(ClientId client);

	/**
	 * @brief Counts the credits of a character, who does not have to be online.
	 * @param player The player, as client ID or name of the character.
	 * @return The credits, or an error.
	 */
	DLL cpp::result<const uint, Error> GetCash(const PlayerRef& player);

	/**
	 * @brief Gives a character credits, all of them or none if the character would have more than the server allows.
	 * @param player The player, as client ID or name of the character.
	 * @param amount The number of credits.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddCash(const PlayerRef& player, uint amount);

	/**
	 * @brief Takes credits from a character.
	 * @param player The player, as client ID or name of the character.
	 * @param amount The number of credits.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> RemoveCash(const PlayerRef& player, uint amount);

	/**
	 * @brief Gives credits to a character or takes them away. This also works if the character is offline.
	 * @param player The player, as client ID or name of the character.
	 * @param amount The number of credits. It is negative to take them away.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AdjustCash(const PlayerRef& player, int amount);

	/**
	 * @brief Checks whether a player has this many credits, and tells them if not.
	 * @param client The player.
	 * @param amount The number of credits.
	 * @return True if that is the case.
	 */
	DLL bool CanPay(ClientId client, uint amount);

	/**
	 * @brief Moves credits from one player to another, and saves both. If this fails, nobody has lost any. Check before this whether the first one has enough
	 * of them.
	 * @param from The player who gives it.
	 * @param to The player who receives it.
	 * @param amount The number of credits.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> GiveCash(ClientId from, ClientId to, uint amount);

	/**
	 * @brief Kicks a player at once.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Kick(const PlayerRef& player);

	/**
	 * @brief Kicks a player after telling them why.
	 * @param player The player, as client ID or name of the character.
	 * @param reason The reason. If it is empty, the player is kicked at once.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> KickReason(const PlayerRef& player, const std::wstring& reason);

	/**
	 * @brief Bans an account, or lifts the ban.
	 * @param player The player, as client ID or name of the character.
	 * @param ban Whether it is banned.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Ban(const PlayerRef& player, bool ban);

	/**
	 * @brief Bans a player for some time.
	 * @param player The player, as client ID or name of the character.
	 * @param duration For how many minutes.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> TempBan(const PlayerRef& player, uint duration);

	/**
	 * @brief Moves a player to a base. If the character is offline, its file is changed, and whoever is on the account is kicked.
	 * @param player The player, as client ID or name of the character.
	 * @param base The base, as ID or nickname.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Beam(const PlayerRef& player, const IdOrName& base);

	/**
	 * @brief Saves the character of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SaveChar(const PlayerRef& player);

	/**
	 * @brief Finds what is in the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param remainingHoldSize Receives how much still fits in the cargo hold.
	 * @return The cargo and the equipment, or an error. If the character is offline, this is only the cargo, and the IDs are the places in the file.
	 */
	DLL cpp::result<const std::list<CargoInfo>, Error> EnumCargo(const PlayerRef& player, int& remainingHoldSize);

	/**
	 * @brief Takes something from the ship of a player. If the character is offline, its file is changed, and whoever is on the account is kicked.
	 * @param player The player, as client ID or name of the character.
	 * @param cargoId The number that the item has in this ship, see EnumCargo.
	 * @param count How many.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> RemoveCargo(const PlayerRef& player, ushort cargoId, int count);

	/**
	 * @brief Puts something in the cargo hold of a player. If the character is offline, its file is changed, and whoever is on the account is kicked.
	 * @param player The player, as client ID or name of the character.
	 * @param goodId The ID of the good.
	 * @param count How many.
	 * @param isMission Whether it belongs to a mission, so that it can't be sold.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddCargo(const PlayerRef& player, uint goodId, int count, bool isMission);

	/**
	 * @brief Puts something in the cargo hold of a player. If the character is offline, its file is changed, and whoever is on the account is kicked.
	 * @param player The player, as client ID or name of the character.
	 * @param good The good, as ID or nickname.
	 * @param count How many.
	 * @param isMission Whether it belongs to a mission, so that it can't be sold.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddCargo(const PlayerRef& player, const std::wstring& good, int count, bool isMission);

	/**
	 * @brief Counts how many of an item are in the cargo hold. Mounted equipment and items for a mission don't count.
	 * @param client The player.
	 * @param archId The ID of the item.
	 * @return How many there are.
	 */
	DLL int CountCargo(ClientId client, uint archId);

	/**
	 * @brief Removes some of an item from the cargo hold.
	 * @param client The player.
	 * @param archId The ID of the item.
	 * @param count How many.
	 * @return False if there are not enough. Nothing is removed then.
	 */
	DLL bool TakeCargo(ClientId client, uint archId, int count);

	/**
	 * @brief Finds how many of an item a ship can have, apart from the size of its cargo hold. Nanobots, shield batteries and ammo take up no space, and the
	 * server accepts any amount of them when it adds cargo.
	 * @param client The player.
	 * @param archId The ID of the item.
	 * @return The limit.
	 */
	DLL int64 GetCargoLimit(ClientId client, uint archId);

	/**
	 * @brief Checks whether a player has mounted an item.
	 * @param client The player.
	 * @param archId The ID of the item.
	 * @return True if that is the case.
	 */
	DLL bool HasMounted(ClientId client, uint archId);

	/**
	 * @brief Renames or deletes a character. A player who is logged in to the account is kicked.
	 * @param player The player, as client ID or name of the character.
	 * @param newCharacterName The new name.
	 * @param onlyDelete Whether the character is deleted instead.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Rename(const PlayerRef& player, const std::wstring& newCharacterName, bool onlyDelete);

	/**
	 * @brief Moves a character to another account. Kicks everyone who is logged in to one of the two accounts.
	 * @param character The name of the character.
	 * @param account The new account.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MoveToAccount(const std::wstring& character, CAccount* account);

	/**
	 * @brief Tells a player the reason, and kicks them later.
	 * @param client The player.
	 * @param reason The reason.
	 * @param interval After how many milliseconds.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MsgAndKick(ClientId client, const std::wstring& reason, uint interval);

	/**
	 * @brief Destroys the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Kill(const PlayerRef& player);

	/**
	 * @brief Finds whether a player can join when the server is almost full.
	 * @param player The player, as client ID or name of the character.
	 * @return Whether there is a reserved slot, or an error.
	 */
	DLL cpp::result<bool, Error> GetReservedSlot(const PlayerRef& player);

	/**
	 * @brief Decides whether a player can join when the server is almost full.
	 * @param player The player, as client ID or name of the character.
	 * @param reservedSlot Whether there is a reserved slot.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetReservedSlot(const PlayerRef& player, bool reservedSlot);

	/**
	 * @brief Sets the reputation of a player to that of a new character. If the character is offline, its file is changed, and whoever is on the account is
	 * kicked.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> ResetRep(const PlayerRef& player);

	/**
	 * @brief Finds everyone who is in the group of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The members, with the player, or an error.
	 */
	DLL cpp::result<std::vector<GroupMember>, Error> GetGroupMembers(const PlayerRef& player);

	/**
	 * @brief Sets what a faction thinks of a player. If the character is offline, its file is changed, and whoever is on the account is kicked.
	 * @param player The player, as client ID or name of the character.
	 * @param repGroup The nickname of the faction.
	 * @param value From -1 (hostile) to 1 (friendly).
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetRep(const PlayerRef& player, const std::wstring& repGroup, float value);

	/**
	 * @brief Finds what a faction thinks of a player. This also works if the character is offline.
	 * @param player The player, as client ID or name of the character.
	 * @param repGroup The faction, as ID or nickname.
	 * @return From -1 (hostile) to 1 (friendly), or an error.
	 */
	DLL cpp::result<float, Error> GetRep(const PlayerRef& player, const IdOrName& repGroup);

	/**
	 * @brief Reads the file of a character, as the server has last saved it.
	 * @param player The player, as client ID or name of the character.
	 * @return The content, or an error.
	 */
	DLL cpp::result<CharacterFile, Error> ReadCharacter(const PlayerRef& player);

	/**
	 * @brief Reads the file of a character, as the server has last saved it.
	 * @param player The player, as client ID or name of the character.
	 * @return The lines of the file, or an error.
	 */
	DLL cpp::result<std::list<std::wstring>, Error> ReadCharFile(const PlayerRef& player);

	/**
	 * @brief Replaces the file of a character. If the player is online, they are kicked, because the server would overwrite the file otherwise.
	 * @param player The player, as client ID or name of the character.
	 * @param data The new content, with a backslash and an n for each new line.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> WriteCharFile(const PlayerRef& player, std::wstring data);

	/**
	 * @brief Lets the server calculate again what the ship and the equipment of a player are worth, which its check for cheaters compares.
	 * @param client The player.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> PlayerRecalculateCRC(ClientId client);

	/**
	 * @brief Finds in which system a player is.
	 * @param client The player.
	 * @return The nickname of the system.
	 */
	DLL std::string GetPlayerSystemS(ClientId client);

	/**
	 * @brief Checks whether anyone is near a player who does not belong to their group.
	 * @param client The player.
	 * @param distance How near, in meters.
	 * @return True if that is the case.
	 */
	DLL bool IsInRange(ClientId client, float distance);

	/**
	 * @brief Replaces the ship of a docked player and everything in it. The new ship is not damaged.
	 * @param client The player.
	 * @param shipArchetype The type of the ship.
	 * @param equipment The equipment and the cargo.
	 * @param weaponGroups The weapon groups, the way the game stores them.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetShip(ClientId client, uint shipArchetype, const EquipDescVector& equipment, const std::string& weaponGroups = "");

	/**
	 * @brief Replaces everything in the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param equip The new cargo and equipment.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetEquip(const PlayerRef& player, const st6::list<EquipDesc>& equip);

	/**
	 * @brief Mounts a piece of equipment on the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param goodId The ID of the good.
	 * @param hardpoint The hardpoint for it.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddEquip(const PlayerRef& player, uint goodId, const std::string& hardpoint);

	/**
	 * @brief Makes the checks for cheaters that the server makes when a player leaves a base, and kicks the player if they fail. Nobody fails them in space.
	 * @param client The player.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AntiCheat(ClientId client);

	/**
	 * @brief Kicks a player later.
	 * @param client The player.
	 * @param seconds After how many seconds.
	 */
	DLL void DelayedKick(ClientId client, uint seconds);

	/**
	 * @brief Deletes a character. A player who is logged in to the account is kicked.
	 * @param account The account.
	 * @param character The name of the character.
	 */
	DLL void DeleteCharacter(CAccount* account, const std::wstring& character);

	/**
	 * @brief Creates a character. A player who is logged in to the account is kicked.
	 * @param account The account.
	 * @param character The name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> NewCharacter(CAccount* account, const std::wstring& character);

	/**
	 * @brief Finds how long a character has been played.
	 * @param player The player, as client ID or name of the character.
	 * @return The time in seconds, or an error.
	 */
	DLL cpp::result<int, Error> GetOnlineTime(const PlayerRef& player);

	/**
	 * @brief Finds the rank of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The rank, or an error.
	 */
	DLL cpp::result<int, Error> GetRank(const PlayerRef& player);

	/**
	 * @brief Finds the faction that a player belongs to.
	 * @param player The player, as client ID or name of the character.
	 * @return The nickname of the faction, e.g. li_n_grp, or an error.
	 */
	DLL cpp::result<std::wstring, Error> GetAffiliation(const PlayerRef& player);

	/**
	 * @brief Finds what a player owns: the credits, and what they would get for the ship, the equipment and the cargo at their last base.
	 * @param player The player, as client ID or name of the character.
	 * @return The number of credits, or an error.
	 */
	DLL cpp::result<const uint, Error> GetShipValue(const PlayerRef& player);

	/**
	 * @brief Calculates what it costs to repair the ship of a player with its equipment.
	 * @param client The player.
	 * @param isDestroyed True for what it would cost if nothing of the ship were left.
	 * @return The price in credits.
	 */
	DLL uint GetRepairCost(ClientId client, bool isDestroyed = false);

	/**
	 * @brief Repairs the ship of a player with its equipment and all of its parts, for example the wings. The player has to be at a base, and doesn't pay for
	 * it.
	 * @param client The player.
	 */
	DLL void RepairShip(ClientId client);

	/**
	 * @brief Moves a ship to another place in the same system.
	 * @param client The player.
	 * @param destination The new position.
	 * @param orientation The new rotation.
	 */
	DLL void RelocateClient(ClientId client, Vector destination, const Matrix& orientation);

	/**
	 * @brief Docks a ship at once. Plugins can forbid this, the same as when players dock by themselves.
	 * @param client The player.
	 * @param dockObject The object with the docking port, in the same system.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> InstantDock(ClientId client, uint dockObject);

	/**
	 * @brief Saves the character of a player.
	 * @param client The player.
	 */
	DLL void SaveChar(ClientId client);

	/**
	 * @brief Finds what a player has targeted.
	 * @param player The player, as client ID or name of the character.
	 * @return The object in space, or an error.
	 */
	DLL cpp::result<const ShipId, Error> GetTarget(const PlayerRef& player);

	/**
	 * @brief Finds which player a player has targeted.
	 * @param player The player, as client ID or name of the character.
	 * @return The other player. The error is TargetIsNotPlayer if it is something else.
	 */
	DLL cpp::result<ClientId, Error> GetTargetClientID(const PlayerRef& player);

	/**
	 * @brief Finds the base at which a player is docked.
	 * @param player The player, as client ID or name of the character.
	 * @return The base. The error is PlayerNotDocked if there is none.
	 */
	DLL cpp::result<const BaseId, Error> GetCurrentBase(const PlayerRef& player);

	/**
	 * @brief Finds the system of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The system, or an error.
	 */
	DLL cpp::result<const SystemId, Error> GetSystem(const PlayerRef& player);

	/**
	 * @brief Finds the ship of a player as an object in space.
	 * @param player The player, as client ID or name of the character.
	 * @return The ship. The error is PlayerNotInSpace if there is none.
	 */
	DLL cpp::result<const ShipId, Error> GetShip(const PlayerRef& player);

	/**
	 * @brief Finds the type of the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The ID of the type, or an error.
	 */
	DLL cpp::result<const uint, Error> GetShipID(const PlayerRef& player);

	/**
	 * @brief Marks an object for a player, or removes the mark.
	 * @param player The player, as client ID or name of the character.
	 * @param objectId The object in space.
	 * @param markStatus 1 for a mark, 0 for none.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MarkObj(const PlayerRef& player, uint objectId, int markStatus);

	/**
	 * @brief Counts how many players a player has killed.
	 * @param player The player, as client ID or name of the character.
	 * @return The number of kills, or an error.
	 */
	DLL cpp::result<int, Error> GetPvpKills(const PlayerRef& player);

	/**
	 * @brief Sets how many players a player has killed.
	 * @param player The player, as client ID or name of the character.
	 * @param killAmount The number of kills.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetPvpKills(const PlayerRef& player, int killAmount);

	/**
	 * @brief Adds one to the players that a player has killed.
	 * @param player The player, as client ID or name of the character.
	 * @return The new number of kills, or an error.
	 */
	DLL cpp::result<int, Error> IncrementPvpKills(const PlayerRef& player);

	/**
	 * @brief Finds a system.
	 * @param nickname The nickname.
	 * @return The ID of the system, or an error.
	 */
	DLL cpp::result<const uint, Error> GetSystemByNickname(std::variant<std::string, std::wstring> nickname);

	/**
	 * @brief Finds the ship for the hook ShipDestroyed.
	 * @param inspect What the hook gets.
	 * @return The ship.
	 */
	DLL CShip* CShipFromShipDestroyed(const DWORD** inspect);

	/**
	 * @brief Finds who has destroyed a ship, for the hook ShipDestroyed.
	 * @param damage The damage that the hook gets.
	 * @param ship The ship, see CShipFromShipDestroyed.
	 * @return The player, or 0 if it was an NPC, a sun or the player who was in it.
	 */
	DLL uint GetKiller(const DamageList* damage, const CShip* ship);

	/**
	 * @brief Finds the best path between two places, like the game does it for the map: through trade lanes, and through jump gates if they are in
	 * different systems. The player doesn't see anything of it.
	 * @param player The player, as client ID or name of the character.
	 * @param start Where it starts.
	 * @param target Where it ends.
	 * @return The waypoints without the start. There are none if the game does not know a way. Or an error.
	 */
	DLL cpp::result<std::vector<Waypoint>, Error> FindBestPath(const PlayerRef& player, const Waypoint& start, const Waypoint& target);

	/**
	 * @brief Sets the waypoints of a player to the best path between two places.
	 * @param player The player, as client ID or name of the character.
	 * @param startSystemId The system where it starts.
	 * @param startPosition The position where it starts.
	 * @param targetSystemId The system where it ends.
	 * @param targetPosition The position where it ends.
	 * @return Always 0, or an error.
	 */
	DLL cpp::result<int, Error> SendBestPath(const PlayerRef& player, int startSystemId, Vector startPosition, int targetSystemId, Vector targetPosition);
} // namespace Hk::Player
