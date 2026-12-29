#include "Missions.hpp"

/** @brief What triggers can wait for. */
namespace Plugins::Missions
{
	/**
	 * @brief Checks whether a condition is about somebody.
	 * @param mission The mission.
	 * @param trigger The trigger. If it is a branch, only its own player or object counts.
	 * @param name The name or the label in the condition.
	 * @param member The player or the object.
	 * @return True if that is the case.
	 */
	static bool IsAbout(const Mission& mission, const ActiveTrigger& trigger, uint name, const Member& member)
	{
		return trigger.branch.id ? member == trigger.branch : IsMeant(mission, name, member);
	}

	/**
	 * @brief Checks whether something is in a list.
	 * @param ids The list. Everything counts if it is empty.
	 * @param id What to look for.
	 * @return True if that is the case.
	 */
	static bool IsIn(const std::vector<uint>& ids, uint id)
	{
		return ids.empty() || std::ranges::find(ids, id) != ids.end();
	}

	/**
	 * @brief Creates a condition that is met as soon as something is the case for somebody.
	 * @param name Who.
	 * @param check Checks whether it is the case.
	 * @return The condition.
	 */
	static Condition WhenSomebody(uint name, const std::function<bool(const Mission&, const Member&)>& check)
	{
		return [name, check](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (event.type != EventType::Check)
				return std::nullopt;
			for (const auto& member : trigger.branch.id ? std::vector {trigger.branch} : FindMembers(mission, name))
			{
				if (check(mission, member))
					return member;
			}
			return std::nullopt;
		};
	}

	/**
	 * @brief Creates a condition that is met as soon as something is the case for a player.
	 * @param name Who.
	 * @param check Checks whether it is the case.
	 * @return The condition.
	 */
	static Condition WhenPlayer(uint name, const std::function<bool(ClientId)>& check)
	{
		return WhenSomebody(name, [check](const Mission&, const Member& member) { return member.isPlayer && IsPlaying(member.id) && check(member.id); });
	}

	/**
	 * @brief Creates a condition that is met when something happens to somebody at a place.
	 * @param type What happens.
	 * @param values The values: who, and the places.
	 * @return The condition.
	 */
	static Condition WhenEvent(EventType type, Values& values)
	{
		const uint name = values.ReadName("the label");
		const auto places = values.ReadNames();
		return [type, name, places](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (event.type != type || !IsAbout(mission, trigger, name, event.who) || !IsIn(places, event.place))
				return std::nullopt;
			return event.who;
		};
	}

	/**
	 * @brief Reads a condition for getting into space or out of it.
	 * @param type What happens.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition WhenSpace(EventType type, Values& values)
	{
		const uint name = values.ReadName("the label");
		const Way way = values.ReadOneOf<Way>({{"any", Way::Any},
		                                          {"jump", Way::Jump},
		                                          {"launch", Way::Launch},
		                                          {"spawn", Way::Spawn},
		                                          {"dock", Way::Dock},
		                                          {"explode", Way::Explode},
		                                          {"vanish", Way::Vanish}},
		    Way::Any);
		const auto systems = values.ReadNames();
		return [type, name, way, systems](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			const bool isMeant = event.type == type && (way == Way::Any || way == event.way) && IsIn(systems, event.place);
			return isMeant && IsAbout(mission, trigger, name, event.who) ? std::optional(event.who) : std::nullopt;
		};
	}

	/**
	 * @brief Reads a condition for players who join a group or leave it.
	 * @param type What happens.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition WhenGroup(EventType type, Values& values)
	{
		const uint label = values.HasMore() ? values.ReadOptionalName() : ANYBODY;
		return [type, label](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			const auto isMeant = [&](ClientId other) {
				return IsAbout(mission, trigger, label, {true, other});
			};
			return event.type == type && std::ranges::any_of(event.others, isMeant) ? std::optional(event.who) : std::nullopt;
		};
	}

	/**
	 * @brief Finds where a ship is.
	 * @param member The player or the ship.
	 * @return Its system and its position, or nothing if it is not in space or not a ship.
	 */
	static std::optional<std::pair<uint, Vector>> GetPlaceOfShip(const Member& member)
	{
		const auto* ship = FindShip(GetSpaceId(member));
		return ship ? std::optional(std::pair<uint, Vector>(ship->iSystem, ship->get_position())) : std::nullopt;
	}

	/**
	 * @brief Reads whether something has to be near or far away.
	 * @param values The values.
	 * @return True if it has to be near.
	 */
	static bool ReadInside(Values& values)
	{
		return values.ReadOneOf<bool>({{"inside", true}, {"outside", false}}, true);
	}

	/**
	 * @brief Reads Cnd_DistVec.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadDistVec(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const Vector position = values.ReadVector();
		const float distance = values.ReadNumber();
		const uint system = values.ReadSystem(true);
		const bool isInside = ReadInside(values);
		const std::string hardpoint = values.ReadText();
		return WhenSomebody(name, [=](const Mission&, const Member& member) {
			const auto place = GetPlaceOfShip(member);
			if (!place || place->first != system)
				return false;
			Vector point = place->second;
			Matrix rotation {};
			if (!hardpoint.empty() && pub::SpaceObj::GetHardpoint(GetSpaceId(member), hardpoint.c_str(), &point, &rotation) != 0)
				point = place->second;
			return (Hk::Math::Distance3D(position, point) < distance) == isInside;
		});
	}

	/**
	 * @brief Reads Cnd_DistObj.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadDistObj(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint otherName = values.ReadName("the name or the label of the other object");
		const float distance = values.ReadNumber();
		const bool isInside = ReadInside(values);
		return WhenSomebody(name, [=](const Mission& mission, const Member& member) {
			const auto place = GetPlaceOfShip(member);
			return place && std::ranges::any_of(FindMembers(mission, otherName), [&](const Member& other) {
				const uint object = GetSpaceId(other);
				uint system = 0;
				Vector position {};
				Matrix rotation {};
				if (!object || other == member || pub::SpaceObj::GetSystem(object, system) != 0 || system != place->first ||
				    pub::SpaceObj::GetLocation(object, position, rotation) != 0)
					return false;
				return (Hk::Math::Distance3D(position, place->second) < distance) == isInside;
			});
		});
	}

	/**
	 * @brief Reads Cnd_InZone.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadInZone(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		std::vector<uint> zones;
		while (values.HasMore())
		{
			const std::string zone = values.ReadText();
			if (values.Check(Universe::get_zone(CreateID(zone.c_str())), "zone", zone))
				zones.push_back(CreateID(zone.c_str()));
		}
		return WhenSomebody(name, [zones](const Mission&, const Member& member) {
			const auto place = GetPlaceOfShip(member);
			return place &&
			    std::ranges::any_of(zones, [&](uint zone) { return pub::Zone::GetSystem(zone) == place->first && pub::Zone::InZone(zone, place->second, 0); });
		});
	}

	/**
	 * @brief Reads Cnd_Cloaked.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadCloaked(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool isCloaked = values.ReadFlag();
		return WhenSomebody(name, [isCloaked](const Mission&, const Member& member) {
			auto* object = ::FindObject(GetSpaceId(member));
			return object && (object->get_cloak_percentage() >= 1) == isCloaked;
		});
	}

	/**
	 * @brief Reads Cnd_HasCargo.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadHasCargo(Values& values)
	{
		const uint label = values.ReadName("the label");
		std::vector<std::pair<uint, int>> cargo;
		while (values.HasMore())
		{
			const std::string good = values.ReadText();
			values.Check(GoodList::find_by_id(CreateID(good.c_str())), "good", good);
			cargo.emplace_back(CreateID(good.c_str()), std::max(1, values.ReadInteger(1)));
		}
		if (cargo.empty())
			values.AddMistake("the cargo is missing.");
		return WhenPlayer(label, [cargo](ClientId client) {
			return std::ranges::all_of(cargo, [client](const auto& wanted) {
				int count = 0;
				for (const auto& item : FindCargo(client, wanted.first))
					count += item.count;
				return count >= wanted.second;
			});
		});
	}

	/**
	 * @brief Reads a condition for the place of a player.
	 * @param values The values: who, and the places.
	 * @param getPlace Finds where a player is. 0 is nowhere.
	 * @return The condition.
	 */
	static Condition ReadPlace(Values& values, const std::function<uint(ClientId)>& getPlace)
	{
		const uint label = values.ReadName("the label");
		const auto places = values.ReadNames();
		return WhenPlayer(label, [places, getPlace](ClientId client) {
			const uint place = getPlace(client);
			return place && IsIn(places, place);
		});
	}

	/**
	 * @brief Finds the system of a player.
	 * @param client The player.
	 * @return The system.
	 */
	static uint GetSystem(ClientId client)
	{
		uint system = 0;
		pub::Player::GetSystem(client, system);
		return system;
	}

	/**
	 * @brief Finds the base of a player.
	 * @param client The player.
	 * @return The base, or 0 if they are in space.
	 */
	static uint GetBase(ClientId client)
	{
		uint base = 0;
		pub::Player::GetBase(client, base);
		return base;
	}

	/**
	 * @brief Reads Cnd_Count.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadCount(Values& values)
	{
		const uint label = values.ReadName("the label");
		const int target = values.ReadInteger();
		const int sign = values.ReadOneOf<int>({{"less", -1}, {"equal", 0}, {"greater", 1}}, 0);
		return [label, target, sign](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (event.type != EventType::Check)
				return std::nullopt;
			const int count = static_cast<int>(FindMembers(mission, label).size());
			return (count > target) - (count < target) == sign ? std::optional(trigger.branch) : std::nullopt;
		};
	}

	/**
	 * @brief Reads Cnd_Timer.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadTimer(Values& values)
	{
		const float shortest = values.ReadNumber();
		const float longest = values.ReadNumber();
		return [shortest, longest](const Mission&, ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (!trigger.end)
				trigger.end = GetNow() + static_cast<mstime>(1000 * (longest > shortest ? Hk::Math::RandomFloat(shortest, longest) : shortest));
			return event.type == EventType::Check && GetNow() >= *trigger.end ? std::optional(trigger.branch) : std::nullopt;
		};
	}

	/**
	 * @brief Reads Cnd_CommComplete.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadCommComplete(Values& values)
	{
		const uint comm = values.ReadName("the name of the message");
		return [comm](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (event.type != EventType::CommComplete || event.mission != mission.id || event.place != comm)
				return std::nullopt;
			return trigger.branch.id ? trigger.branch : event.who;
		};
	}

	/**
	 * @brief Reads Cnd_LeaveMsn.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadLeaveMsn(Values& values)
	{
		const uint label = values.HasMore() ? values.ReadOptionalName() : ANYBODY;
		return [label](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (event.type != EventType::LeaveMission || event.mission != mission.id)
				return std::nullopt;
			const bool isMeant =
			    trigger.branch.id ? trigger.branch == event.who : label == ANYBODY || std::ranges::find(event.others, label) != event.others.end();
			return isMeant ? std::optional(event.who) : std::nullopt;
		};
	}

	/** @brief Reads the button of a dialog. */
	uint ReadButton(Values& values)
	{
		return values.ReadOneOf<uint>({{"close", CENTER_OK}, {"yes", LEFT_YES}, {"no", CENTER_NO}, {"later", RIGHT_LATER}}, CENTER_OK);
	}

	/**
	 * @brief Reads Cnd_PopUpDialog.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadPopUpDialog(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint popUp = values.ReadName("the name of the dialog");
		const uint button = ReadButton(values);
		return [label, popUp, button](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			if (event.type != EventType::DialogClosed || event.button != button || !IsAbout(mission, trigger, label, event.who))
				return std::nullopt;
			const auto shown = mission.popUps.find(event.who.id);
			return shown != mission.popUps.end() && shown->second == popUp ? std::optional(event.who) : std::nullopt;
		};
	}

	/**
	 * @brief Reads who counts as the activator: who has done something, or to whom it has happened.
	 * @param values The values.
	 * @param victim The word for the second one.
	 * @return True if it is the second one.
	 */
	static bool ReadIsVictim(Values& values, std::string_view victim)
	{
		return values.ReadOneOf<bool>({{victim == "destroyed" ? "killer" : "inflictor", false}, {victim, true}}, false);
	}

	/**
	 * @brief Checks who has done something, and to whom.
	 * @param mission The mission.
	 * @param trigger The trigger.
	 * @param event What has happened.
	 * @param victim The name or the label to whom it has to happen.
	 * @param attacker The name or the label who has to do it, or 0 if it can be anybody.
	 * @param isVictim Whether a branch is about the victim.
	 * @return True if it is what the condition waits for.
	 */
	static bool IsAttack(const Mission& mission, const ActiveTrigger& trigger, const Event& event, uint victim, uint attacker, bool isVictim)
	{
		const bool isBranch = trigger.branch.id;
		const bool isRightVictim = isBranch && isVictim ? trigger.branch == event.who : IsMeant(mission, victim, event.who);
		const bool isRightAttacker = isBranch && !isVictim ? trigger.branch == event.by : !attacker || IsMeant(mission, attacker, event.by);
		return isRightVictim && isRightAttacker;
	}

	/**
	 * @brief Reads Cnd_Destroyed.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadDestroyed(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const int target = values.ReadInteger();
		const Way way = values.ReadOneOf<Way>({{"any", Way::Any}, {"explode", Way::Explode}, {"vanish", Way::Vanish}}, Way::Any);
		const uint killer = values.ReadOptionalName();
		const bool isVictim = ReadIsVictim(values, "destroyed");
		return [=](const Mission& mission, ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			// Waiting for the last one is over if there is none
			if (target < 0 && event.type == EventType::Check && FindMembers(mission, name).empty())
				return Member {};
			if (event.type != EventType::Destroyed || (way != Way::Any && way != event.way) || !IsAttack(mission, trigger, event, name, killer, isVictim))
				return std::nullopt;

			const bool isLast = target < 0 ? FindMembers(mission, name).size() <= 1 : ++trigger.count >= target;
			return isLast ? std::optional(isVictim ? event.who : event.by) : std::nullopt;
		};
	}

	/**
	 * @brief Reads Cnd_HealthDec or Cnd_HealthInc.
	 * @param values The values.
	 * @param isRepair Whether it is the second one.
	 * @return The condition.
	 */
	static Condition ReadHealth(Values& values, bool isRepair)
	{
		const uint name = values.ReadName("the name or the label");
		const float limit = values.ReadNumber();
		const bool isVictim = ReadIsVictim(values, isRepair ? "repaired" : "damaged");
		while (values.HasMore())
		{
			if (const std::string part = values.ReadText(); ToLower(part) != "root")
				values.AddMistake(std::format("only the hull (Root) can be checked, but not '{}'.", part));
		}
		return [=](const Mission& mission, const ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			const bool isRightEvent = event.type == (isRepair ? EventType::Repaired : EventType::Hit) && event.health;
			if (!isRightEvent || (isRepair ? *event.health < limit : *event.health > limit))
				return std::nullopt;
			const bool isMeant = IsAbout(mission, trigger, name, event.who);
			return isMeant ? std::optional(isVictim ? event.who : event.by) : std::nullopt;
		};
	}

	/**
	 * @brief Reads Cnd_ProjHitCount.
	 * @param values The values.
	 * @return The condition.
	 */
	static Condition ReadProjHitCount(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const int target = values.ReadInteger(1);
		const auto surface = values.ReadOneOf<HitKind>({{"any", HitKind::Any}, {"hull", HitKind::Hull}, {"shield", HitKind::Shield}}, HitKind::Any);
		const auto weapon =
		    values.ReadOneOf<HitKind>({{"any", HitKind::Any}, {"projectile", HitKind::Projectile}, {"explosion", HitKind::Explosion}}, HitKind::Any);
		const uint attacker = values.ReadOptionalName();
		const bool isVictim = ReadIsVictim(values, "damaged");
		return [=](const Mission& mission, ActiveTrigger& trigger, const Event& event) -> std::optional<Member> {
			const bool isRightHit = event.type == EventType::Hit && event.weapon != HitKind::Any && (surface == HitKind::Any || surface == event.surface) &&
			    (weapon == HitKind::Any || weapon == event.weapon);
			if (!isRightHit || !IsAttack(mission, trigger, event, name, attacker, isVictim))
				return std::nullopt;

			trigger.count++;
			if (trigger.count < target)
				return std::nullopt;
			return isVictim ? event.who : event.by;
		};
	}

	/** @brief Reads a condition. */
	Condition ReadCondition(const std::string& name, Values& values)
	{
		static const std::map<std::string, std::function<Condition(Values&)>> readers = {
		    {"true",
		        [](Values&) -> Condition {
			        return [](const Mission&, const ActiveTrigger& trigger, const Event&) {
				        return std::optional(trigger.branch);
			        };
		        }},
		    {"timer", ReadTimer},
		    {"count", ReadCount},
		    {"baseenter", std::bind_front(WhenEvent, EventType::BaseEnter)},
		    {"baseexit", std::bind_front(WhenEvent, EventType::BaseExit)},
		    {"launchcomplete", std::bind_front(WhenEvent, EventType::LaunchComplete)},
		    {"jumpincomplete", std::bind_front(WhenEvent, EventType::JumpInComplete)},
		    {"systemspaceenter", std::bind_front(WhenSpace, EventType::SpaceEnter)},
		    {"systemspaceexit", std::bind_front(WhenSpace, EventType::SpaceExit)},
		    {"joingroup", std::bind_front(WhenGroup, EventType::JoinGroup)},
		    {"leavegroup", std::bind_front(WhenGroup, EventType::LeaveGroup)},
		    {"leavemsn", ReadLeaveMsn},
		    {"onbase", [](Values& all) { return ReadPlace(all, GetBase); }},
		    {"insystem", [](Values& all) { return ReadPlace(all, GetSystem); }},
		    {"inspace", [](Values& all) { return ReadPlace(all, [](ClientId client) { return GetSpaceId({true, client}) ? GetSystem(client) : 0; }); }},
		    {"inzone", ReadInZone},
		    {"distvec", ReadDistVec},
		    {"distobj", ReadDistObj},
		    {"cloaked", ReadCloaked},
		    {"hascargo", ReadHasCargo},
		    {"healthdec", [](Values& all) { return ReadHealth(all, false); }},
		    {"healthinc", [](Values& all) { return ReadHealth(all, true); }},
		    {"projhitcount", ReadProjHitCount},
		    {"destroyed", ReadDestroyed},
		    {"commcomplete", ReadCommComplete},
		    {"popupdialog", ReadPopUpDialog},
		};
		const auto reader = readers.find(name);
		if (reader == readers.end())
		{
			values.AddMistake(std::format("there is no condition with the name 'Cnd_{}'.", name));
			return nullptr;
		}
		return reader->second(values);
	}
} // namespace Plugins::Missions
