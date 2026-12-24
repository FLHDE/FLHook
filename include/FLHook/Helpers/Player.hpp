#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <utility>
#include <variant>
#include <vector>

/** @brief An item of a player, in the cargo hold or mounted on the ship. */
struct CARGO_INFO
{
	uint iId;
	int iCount;
	uint iArchId;
	float fStatus;
	bool bMission;
	bool bMounted;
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
	 * @param iGroupId The group.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddToGroup(ClientId client, uint iGroupId);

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
	DLL cpp::result<const uint, Error> GetCash(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Gives a character credits, all of them or none if the character would have more than the server allows.
	 * @param player The player, as client ID or name of the character.
	 * @param uAmount The number of credits.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddCash(const std::variant<uint, std::wstring>& player, uint uAmount);

	/**
	 * @brief Takes credits from a character.
	 * @param player The player, as client ID or name of the character.
	 * @param uAmount The number of credits.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> RemoveCash(const std::variant<uint, std::wstring>& player, uint uAmount);

	/**
	 * @brief Gives credits to a character or takes them away. This also works if the character is offline.
	 * @param player The player, as client ID or name of the character.
	 * @param iAmount The number of credits. It is negative to take them away.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AdjustCash(const std::variant<uint, std::wstring>& player, int iAmount);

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
	DLL cpp::result<void, Error> Kick(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Kicks a player after telling them why.
	 * @param player The player, as client ID or name of the character.
	 * @param wscReason The reason. If it is empty, the player is kicked at once.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> KickReason(const std::variant<uint, std::wstring>& player, const std::wstring& wscReason);

	/**
	 * @brief Bans an account, or lifts the ban.
	 * @param player The player, as client ID or name of the character.
	 * @param bBan Whether it is banned.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Ban(const std::variant<uint, std::wstring>& player, bool bBan);

	/**
	 * @brief Bans a player for some time.
	 * @param player The player, as client ID or name of the character.
	 * @param duration For how many minutes.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> TempBan(const std::variant<uint, std::wstring>& player, uint duration);

	/**
	 * @brief Moves a player to a base.
	 * @param player The player, as client ID or name of the character.
	 * @param base The base, as ID or nickname.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Beam(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& base);

	/**
	 * @brief Saves the character of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SaveChar(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds what is in the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param iRemainingHoldSize Receives how much still fits in the cargo hold.
	 * @return The cargo and the equipment, or an error.
	 */
	DLL cpp::result<const std::list<CARGO_INFO>, Error> EnumCargo(const std::variant<uint, std::wstring>& player, int& iRemainingHoldSize);

	/**
	 * @brief Takes something from the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param cargoId The number that the item has in this ship, see EnumCargo.
	 * @param count How many.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> RemoveCargo(const std::variant<uint, std::wstring>& player, ushort cargoId, int count);

	/**
	 * @brief Puts something in the cargo hold of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param iGoodId The ID of the good.
	 * @param iCount How many.
	 * @param bMission Whether it belongs to a mission, so that it can't be sold.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, uint iGoodId, int iCount, bool bMission);

	/**
	 * @brief Puts something in the cargo hold of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param wscGood The good, as ID or nickname.
	 * @param iCount How many.
	 * @param bMission Whether it belongs to a mission, so that it can't be sold.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, const std::wstring& wscGood, int iCount, bool bMission);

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
	 * @param wscNewCharname The new name.
	 * @param bOnlyDelete Whether the character is deleted instead.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Rename(const std::variant<uint, std::wstring>& player, const std::wstring& wscNewCharname, bool bOnlyDelete);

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
	 * @param wscReason The reason.
	 * @param iIntervall After how many milliseconds.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MsgAndKick(ClientId client, const std::wstring& wscReason, uint iIntervall);

	/**
	 * @brief Destroys the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Kill(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds whether a player can join when the server is almost full.
	 * @param player The player, as client ID or name of the character.
	 * @return Whether there is a reserved slot, or an error.
	 */
	DLL cpp::result<bool, Error> GetReservedSlot(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Decides whether a player can join when the server is almost full.
	 * @param player The player, as client ID or name of the character.
	 * @param bReservedSlot Whether there is a reserved slot.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetReservedSlot(const std::variant<uint, std::wstring>& player, bool bReservedSlot);

	/**
	 * @brief Sets the reputation of a player to that of a new character.
	 * @param player The player, as client ID or name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> ResetRep(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds everyone who is in the group of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The members, with the player, or an error.
	 */
	DLL cpp::result<std::vector<GroupMember>, Error> GetGroupMembers(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Sets what a faction thinks of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param wscRepGroup The nickname of the faction.
	 * @param fValue From -1 (hostile) to 1 (friendly).
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetRep(const std::variant<uint, std::wstring>& player, const std::wstring& wscRepGroup, float fValue);

	/**
	 * @brief Finds what a faction thinks of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param repGroup The faction, as ID or nickname.
	 * @return From -1 (hostile) to 1 (friendly), or an error.
	 */
	DLL cpp::result<float, Error> GetRep(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& repGroup);

	/**
	 * @brief Reads the file of a character.
	 * @param player The player, as client ID or name of the character.
	 * @return The lines of the file, or an error.
	 */
	DLL cpp::result<std::list<std::wstring>, Error> ReadCharFile(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Replaces the file of a character. The player has to be online.
	 * @param player The player, as client ID or name of the character.
	 * @param wscData The new content, with a backslash and an n for each new line.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> WriteCharFile(const std::variant<uint, std::wstring>& player, std::wstring wscData);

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
	 * @param fDistance How near, in meters.
	 * @return True if that is the case.
	 */
	DLL bool IsInRange(ClientId client, float fDistance);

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
	DLL cpp::result<void, Error> SetEquip(const std::variant<uint, std::wstring>& player, const st6::list<EquipDesc>& equip);

	/**
	 * @brief Mounts a piece of equipment on the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @param iGoodId The ID of the good.
	 * @param scHardpoint The hardpoint for it.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AddEquip(const std::variant<uint, std::wstring>& player, uint iGoodId, const std::string& scHardpoint);

	/**
	 * @brief Makes the checks for cheaters that the server makes when a player leaves a base, and kicks the player if they fail. Nobody fails them in space.
	 * @param client The player.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> AntiCheat(ClientId client);

	/**
	 * @brief Kicks a player later.
	 * @param client The player.
	 * @param secs After how many seconds.
	 */
	DLL void DelayedKick(ClientId client, uint secs);

	/**
	 * @brief Deletes a character. A player who is logged in to the account is kicked.
	 * @param acc The account.
	 * @param character The name of the character.
	 */
	DLL void DeleteCharacter(CAccount* acc, const std::wstring& character);

	/**
	 * @brief Creates a character. A player who is logged in to the account is kicked.
	 * @param acc The account.
	 * @param character The name of the character.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> NewCharacter(CAccount* acc, std::wstring& character);

	/**
	 * @brief Finds how long a character has been played.
	 * @param player The player, as client ID or name of the character.
	 * @return The time in seconds, or an error.
	 */
	DLL cpp::result<int, Error> GetOnlineTime(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds the rank of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The rank, or an error.
	 */
	DLL cpp::result<int, Error> GetRank(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds the faction that a player belongs to.
	 * @param player The player, as client ID or name of the character.
	 * @return The nickname of the faction, e.g. li_n_grp, or an error.
	 */
	DLL cpp::result<std::wstring, Error> GetAffiliation(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds what a player owns: the credits, and what they would get for the ship, the equipment and the cargo at their last base.
	 * @param player The player, as client ID or name of the character.
	 * @return The number of credits, or an error.
	 */
	DLL cpp::result<const uint, Error> GetShipValue(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Moves a ship to another place in the same system.
	 * @param client The player.
	 * @param vDestination The new position.
	 * @param mOrientation The new rotation.
	 */
	DLL void RelocateClient(ClientId client, Vector vDestination, const Matrix& mOrientation);

	/**
	 * @brief Docks a ship at once. Plugins can forbid this, the same as when players dock by themselves.
	 * @param client The player.
	 * @param iDockObj The object with the docking port, in the same system.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> InstantDock(ClientId client, uint iDockObj);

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
	DLL cpp::result<const ShipId, Error> GetTarget(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds which player a player has targeted.
	 * @param player The player, as client ID or name of the character.
	 * @return The other player. The error is TargetIsNotPlayer if it is something else.
	 */
	DLL cpp::result<ClientId, Error> GetTargetClientID(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds the base at which a player is docked.
	 * @param player The player, as client ID or name of the character.
	 * @return The base. The error is PlayerNotDocked if there is none.
	 */
	DLL cpp::result<const BaseId, Error> GetCurrentBase(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds the system of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The system, or an error.
	 */
	DLL cpp::result<const SystemId, Error> GetSystem(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds the ship of a player as an object in space.
	 * @param player The player, as client ID or name of the character.
	 * @return The ship. The error is PlayerNotInSpace if there is none.
	 */
	DLL cpp::result<const ShipId, Error> GetShip(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds the type of the ship of a player.
	 * @param player The player, as client ID or name of the character.
	 * @return The ID of the type, or an error.
	 */
	DLL cpp::result<const uint, Error> GetShipID(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Marks an object for a player, or removes the mark.
	 * @param player The player, as client ID or name of the character.
	 * @param objId The object in space.
	 * @param markStatus 1 for a mark, 0 for none.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MarkObj(const std::variant<uint, std::wstring>& player, uint objId, int markStatus);

	/**
	 * @brief Counts how many players a player has killed.
	 * @param player The player, as client ID or name of the character.
	 * @return The number of kills, or an error.
	 */
	DLL cpp::result<int, Error> GetPvpKills(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Sets how many players a player has killed.
	 * @param player The player, as client ID or name of the character.
	 * @param killAmount The number of kills.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SetPvpKills(const std::variant<uint, std::wstring>& player, int killAmount);

	/**
	 * @brief Adds one to the players that a player has killed.
	 * @param player The player, as client ID or name of the character.
	 * @return The new number of kills, or an error.
	 */
	DLL cpp::result<int, Error> IncrementPvpKills(const std::variant<uint, std::wstring>& player);

	/**
	 * @brief Finds a system.
	 * @param nickname The nickname.
	 * @return The ID of the system, or an error.
	 */
	DLL cpp::result<const uint, Error> GetSystemByNickname(std::variant<std::string, std::wstring> nickname);

	/**
	 * @brief Finds the ship for the hook ShipDestroyed.
	 * @param ecx What the hook gets.
	 * @return The ship.
	 */
	DLL CShip* CShipFromShipDestroyed(const DWORD** ecx);

	/**
	 * @brief Finds who has destroyed a ship, for the hook ShipDestroyed.
	 * @param damage The damage that the hook gets.
	 * @param ship The ship, see CShipFromShipDestroyed.
	 * @return The player, or 0 if it was an NPC, a sun or the player who was in it.
	 */
	DLL ClientId GetKiller(const DamageList* damage, const CShip* ship);

	/**
	 * @brief Sets the waypoints of a player to the best path between two places.
	 * @param player The player, as client ID or name of the character.
	 * @param iStartSysId The system where it starts.
	 * @param vStartPos The position where it starts.
	 * @param iTargetSysId The system where it ends.
	 * @param vTargetPos The position where it ends.
	 * @return Always 0, or an error.
	 */
	DLL cpp::result<int, Error> SendBestPath(
	    const std::variant<uint, std::wstring>& player, int iStartSysId, Vector vStartPos, int iTargetSysId, Vector vTargetPos);
} // namespace Hk::Player
