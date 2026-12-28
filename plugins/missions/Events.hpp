#pragma once
#include <FLHook.hpp>

/** @brief What can happen to players and to things in space. */
namespace Plugins::Missions
{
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

	/**
	 * @brief Writes down that something has happened. The triggers get to know it at the next update of the server.
	 * @param event What has happened.
	 */
	void Raise(Event event);
} // namespace Plugins::Missions
