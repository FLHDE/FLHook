#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <list>
#include <string>
#include <utility>
#include <variant>
#include <vector>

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

struct GroupMember
{
	ClientId client;
	std::wstring character;
};

namespace Hk::Player
{
	DLL cpp::result<void, Error> AddToGroup(ClientId client, uint iGroupId);
	DLL cpp::result<const uint, Error> GetGroupID(ClientId client);
	DLL cpp::result<const uint, Error> GetCash(const std::variant<uint, std::wstring>& player);
	//! Adds all of it, or nothing if the character would have more than the server allows.
	DLL cpp::result<void, Error> AddCash(const std::variant<uint, std::wstring>& player, uint uAmount);
	DLL cpp::result<void, Error> RemoveCash(const std::variant<uint, std::wstring>& player, uint uAmount);
	DLL cpp::result<void, Error> AdjustCash(const std::variant<uint, std::wstring>& player, int iAmount);
	//! Whether a player has this many credits. Tells them if not.
	DLL bool CanPay(ClientId client, uint amount);
	//! Moves credits from one player to another, who have to be online, and saves both. If this fails, nobody has lost any. Check before this whether the first
	//! one has enough of them.
	DLL cpp::result<void, Error> GiveCash(ClientId from, ClientId to, uint amount);
	DLL cpp::result<void, Error> Kick(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> KickReason(const std::variant<uint, std::wstring>& player, const std::wstring& wscReason);
	DLL cpp::result<void, Error> Ban(const std::variant<uint, std::wstring>& player, bool bBan);
	DLL cpp::result<void, Error> TempBan(const std::variant<uint, std::wstring>& player, uint duration);
	DLL cpp::result<void, Error> Beam(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& base);
	DLL cpp::result<void, Error> SaveChar(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const std::list<CARGO_INFO>, Error> EnumCargo(const std::variant<uint, std::wstring>& player, int& iRemainingHoldSize);
	DLL cpp::result<void, Error> RemoveCargo(const std::variant<uint, std::wstring>& player, ushort cargoId, int count);
	DLL cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, uint iGoodId, int iCount, bool bMission);
	DLL cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, const std::wstring& wscGood, int iCount, bool bMission);
	//! How many of an item are in the cargo hold. Mounted equipment and items for a mission don't count.
	DLL int CountCargo(ClientId client, uint archId);
	//! Removes some of an item from the cargo hold. Returns false, and removes nothing, if there are not enough.
	DLL bool TakeCargo(ClientId client, uint archId, int count);
	//! How many of an item a ship can have, apart from the size of its cargo hold. Nanobots, shield batteries and ammo take up no space, and the server
	//! accepts any amount of them when it adds cargo.
	DLL int64 GetCargoLimit(ClientId client, uint archId);
	DLL bool HasMounted(ClientId client, uint archId);
	DLL cpp::result<void, Error> Rename(const std::variant<uint, std::wstring>& player, const std::wstring& wscNewCharname, bool bOnlyDelete);
	/// Moves a character to another account. Kicks everyone who is logged in to one of the two accounts.
	DLL cpp::result<void, Error> MoveToAccount(const std::wstring& character, CAccount* account);
	DLL cpp::result<void, Error> MsgAndKick(ClientId client, const std::wstring& wscReason, uint iIntervall);
	DLL cpp::result<void, Error> Kill(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<bool, Error> GetReservedSlot(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> SetReservedSlot(const std::variant<uint, std::wstring>& player, bool bReservedSlot);
	DLL cpp::result<void, Error> ResetRep(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<std::vector<GroupMember>, Error> GetGroupMembers(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> SetRep(const std::variant<uint, std::wstring>& player, const std::wstring& wscRepGroup, float fValue);
	DLL cpp::result<float, Error> GetRep(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& repGroup);
	DLL cpp::result<std::list<std::wstring>, Error> ReadCharFile(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> WriteCharFile(const std::variant<uint, std::wstring>& player, std::wstring wscData);
	DLL cpp::result<void, Error> PlayerRecalculateCRC(ClientId client);
	DLL std::string GetPlayerSystemS(ClientId client);
	DLL bool IsInRange(ClientId client, float fDistance);
	//! Replaces the ship of a docked player and everything in it. The new ship is not damaged.
	DLL cpp::result<void, Error> SetShip(ClientId client, uint shipArchetype, const EquipDescVector& equipment, const std::string& weaponGroups = "");
	DLL cpp::result<void, Error> SetEquip(const std::variant<uint, std::wstring>& player, const st6::list<EquipDesc>& equip);
	DLL cpp::result<void, Error> AddEquip(const std::variant<uint, std::wstring>& player, uint iGoodId, const std::string& scHardpoint);
	DLL cpp::result<void, Error> AntiCheat(ClientId client);
	DLL void DelayedKick(ClientId client, uint secs);
	DLL void DeleteCharacter(CAccount* acc, const std::wstring& character);
	DLL cpp::result<void, Error> NewCharacter(CAccount* acc, std::wstring& character);
	DLL cpp::result<int, Error> GetOnlineTime(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<int, Error> GetRank(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<std::wstring, Error> GetAffiliation(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const uint, Error> GetShipValue(const std::variant<uint, std::wstring>& player);
	DLL void RelocateClient(ClientId client, Vector vDestination, const Matrix& mOrientation);
	DLL cpp::result<void, Error> InstantDock(ClientId client, uint iDockObj);
	DLL void SaveChar(ClientId client);
	DLL cpp::result<const ShipId, Error> GetTarget(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<ClientId, Error> GetTargetClientID(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const BaseId, Error> GetCurrentBase(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const SystemId, Error> GetSystem(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const ShipId, Error> GetShip(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const uint, Error> GetShipID(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> MarkObj(const std::variant<uint, std::wstring>& player, uint objId, int markStatus);
	DLL cpp::result<int, Error> GetPvpKills(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<void, Error> SetPvpKills(const std::variant<uint, std::wstring>& player, int killAmount);
	DLL cpp::result<int, Error> IncrementPvpKills(const std::variant<uint, std::wstring>& player);
	DLL cpp::result<const uint, Error> GetSystemByNickname(std::variant<std::string, std::wstring> nickname);
	DLL CShip* CShipFromShipDestroyed(const DWORD** ecx);
	//! For the hook ShipDestroyed: the player who has destroyed this ship. 0 if it was an NPC, a sun or the player who was in it.
	DLL ClientId GetKiller(const DamageList* damage, const CShip* ship);
	DLL cpp::result<int, Error> SendBestPath(
	    const std::variant<uint, std::wstring>& player, int iStartSysId, Vector vStartPos, int iTargetSysId, Vector vTargetPos);
} // namespace Hk::Player
