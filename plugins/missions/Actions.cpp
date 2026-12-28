#include "Missions.hpp"

/** @brief What triggers can do. */
namespace Plugins::Missions
{
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// For whom
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Creates an action that does something for players.
	 * @param label Which players. Everything else with this label is left out.
	 * @param action What it does for each of them.
	 * @return The action.
	 */
	static Action ForPlayers(uint label, const std::function<void(Mission&, ClientId)>& action)
	{
		return [label, action](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, label, activator))
			{
				if (member.isPlayer && IsPlaying(member.id))
					action(mission, member.id);
			}
		};
	}

	/**
	 * @brief Creates an action that does something with things in space.
	 * @param name Their name or label.
	 * @param withPlayers Whether the ships of players count as well.
	 * @param action What it does with each of them.
	 * @return The action.
	 */
	static Action ForObjects(uint name, bool withPlayers, const std::function<void(Mission&, uint)>& action)
	{
		return [name, withPlayers, action](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				const uint object = withPlayers || !member.isPlayer ? GetSpaceId(member) : 0;
				if (object)
					action(mission, object);
			}
		};
	}

	/**
	 * @brief Reads the ID of something that has to exist in the game.
	 * @param values The values.
	 * @param what What it is, for the message if it does not exist.
	 * @param exists Checks whether it exists.
	 * @return The ID.
	 */
	static uint ReadId(Values& values, const char* what, const std::function<bool(uint)>& exists)
	{
		const std::string name = values.ReadText();
		const uint id = CreateID(name.c_str());
		values.Check(!name.empty() && exists(id), what, name);
		return id;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Triggers and missions
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Chooses one of several triggers.
	 * @param triggers The triggers with their weights. If there is only one, this is its probability.
	 * @return The trigger, or 0 if none was chosen.
	 */
	static uint Choose(const Choice& triggers)
	{
		float total = triggers.size() == 1 ? 1.0f : 0.0f;
		if (triggers.size() > 1)
		{
			for (const float weight : std::views::values(triggers))
				total += std::max(0.0f, weight);
		}
		float number = Hk::Math::RandomFloat(0, total);
		for (const auto& [name, weight] : triggers)
		{
			if (weight > 0 && (number < weight || weight >= total))
				return name;
			number -= std::max(0.0f, weight);
		}
		return 0;
	}

	// Activates or deactivates a trigger. The member is the one of the branch, or nobody.
	using Switch = void (*)(Mission&, uint, const Member&);

	/**
	 * @brief Reads an action that activates or deactivates a trigger of this mission.
	 * @param change What it does with the trigger.
	 * @param isBranch Whether it is only about the activator.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadTrigger(Switch change, bool isBranch, Values& values)
	{
		const Choice triggers = values.ReadTriggers();
		return [=](Mission& mission, const Member& activator) {
			const uint trigger = Choose(triggers);
			if (trigger && (!isBranch || activator.id))
				change(mission, trigger, isBranch ? activator : Member {});
		};
	}

	/**
	 * @brief Reads an action that activates or deactivates a trigger of another mission.
	 * @param change What it does with the trigger.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadMsnTrigger(Switch change, Values& values)
	{
		const uint name = values.ReadName("the name of the mission");
		const Choice triggers = values.ReadTriggers(true);
		return [=](const Mission&, const Member&) {
			auto* other = FindMission(name);
			if (const uint trigger = Choose(triggers); trigger && other)
				change(*other, trigger, {});
		};
	}

	/**
	 * @brief Reads Act_ActMsn.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadActMsn(Values& values)
	{
		const std::string name = values.ReadText();
		const auto labels = values.ReadNames();
		return [name, labels](const Mission& mission, const Member&) {
			const auto* definition = FindDefinition(CreateID(name.c_str()));
			auto* other = definition ? StartMission(*definition) : nullptr;
			if (!other)
			{
				Console::ConWarn(std::format(
				    "The mission {} can't start {}, because it {}.", mission.definition->nickname, name, definition ? "is running already" : "does not exist"));
				return;
			}
			for (const auto& [label, members] : mission.labels)
			{
				if (std::ranges::find(labels, label) == labels.end() && std::ranges::find(labels, ALL) == labels.end())
					continue;
				for (const auto& member : members)
				{
					if (member.isPlayer)
						AddLabel(*other, member, label);
				}
			}
		};
	}

	/**
	 * @brief Reads Act_LeaveMsn.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLeaveMsn(Values& values)
	{
		enum class Result
		{
			Silent,
			Success,
			Failure
		};
		constexpr uint SUCCESS_TEXT = 1231;
		const uint label = values.ReadName("the label");
		const auto result = values.ReadOneOf<Result>({{"silent", Result::Silent}, {"success", Result::Success}, {"failure", Result::Failure}}, Result::Silent);
		const uint text = values.ReadInteger();
		return ForPlayers(label, [result, text](Mission& mission, ClientId client) {
			RemovePlayer(mission, client);
			if (result == Result::Silent)
				return;

			const bool isSuccess = result == Result::Success;
			pub::Audio::Tryptich music;
			music.overrideMusic = CreateID(isSuccess ? "music_victory" : "music_failure");
			music.playOnce = true;
			music.crossFadeSeconds = isSuccess ? 0.25f : 1.0f;
			pub::Audio::SetMusic(client, music);
			if (isSuccess)
				pub::Player::DisplayMissionMessage(client, CreateText(SUCCESS_TEXT), MissionMessageType_Type3, false);
			else if (text)
				pub::Player::DisplayMissionMessage(client, CreateText(text), MissionMessageType_Type1, false);
		});
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Players
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Reads Act_AddCargo.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadAddCargo(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint good = ReadId(values, "good", [](uint id) { return GoodList::find_by_id(id) && Archetype::GetEquipment(id); });
		const int count = values.ReadInteger();
		const bool isMission = values.ReadFlag();
		if (count <= 0)
			values.AddMistake("the number of items has to be 1 or more.");
		return ForPlayers(label, [=](const Mission&, ClientId client) {
			float space = 0;
			pub::Player::GetRemainingHoldSize(client, space);
			if (space >= Archetype::GetEquipment(good)->fVolume * static_cast<float>(count))
				Hk::Player::AddCargo(client, good, count, isMission);
		});
	}

	/**
	 * @brief Reads Act_RemoveCargo.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadRemoveCargo(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint good = ReadId(values, "good", [](uint id) { return GoodList::find_by_id(id); });
		const int count = values.ReadInteger();
		return ForPlayers(label, [=](const Mission&, ClientId client) {
			int left = count;
			for (const auto& item : FindCargo(client, good))
			{
				const int part = std::min(left, item.count);
				if (part <= 0)
					break;
				Hk::Player::RemoveCargo(client, static_cast<ushort>(item.id), part);
				left -= part;
			}
		});
	}

	/**
	 * @brief Changes the money of a player, but not beyond what is possible.
	 * @param client The player.
	 * @param amount How much they get. It can be negative.
	 */
	static void ChangeCash(ClientId client, int64 amount)
	{
		int cash = 0;
		pub::Player::InspectCash(client, cash);
		pub::Player::AdjustCash(client, static_cast<int>(std::clamp<int64>(cash + amount, 0, std::numeric_limits<int>::max()) - cash));
	}

	/**
	 * @brief Reads Act_AdjAcct.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadAdjAcct(Values& values)
	{
		const uint label = values.ReadName("the label");
		const int amount = values.ReadInteger();
		const bool isShared = values.ReadFlag();
		return [=](Mission& mission, const Member& activator) {
			const auto members = FindMembers(mission, label, activator);
			const auto players = std::ranges::count_if(members, [](const Member& member) { return member.isPlayer && IsPlaying(member.id); });
			const int share = isShared && players > 0 ? amount / static_cast<int>(players) : amount;
			ForPlayers(label, [share](const Mission&, ClientId client) { ChangeCash(client, share); })(mission, activator);
		};
	}

	/**
	 * @brief Reads Act_AdjRep.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadAdjRep(Values& values)
	{
		const uint label = values.ReadName("the label");
		const std::string faction = values.ReadText();
		uint group = UINT_MAX;
		pub::Reputation::GetReputationGroup(group, faction.c_str());
		values.Check(group != UINT_MAX, "faction", faction);

		const float change = values.IsNumberNext() ? values.ReadNumber()
		                                           : GetReputationChange(faction,
		                                                 values.ReadOneOf<std::string>({{"objectdestruction", "object_destruction"},
		                                                                                   {"missionsuccess", "random_mission_success"},
		                                                                                   {"missionfailure", "random_mission_failure"},
		                                                                                   {"missionabortion", "random_mission_abortion"}},
		                                                     "object_destruction"));
		return ForPlayers(label, [faction, change](const Mission&, ClientId client) { ChangeReputation(client, faction, change); });
	}

	/**
	 * @brief Reads Act_SetShipAndLoadout.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetShipAndLoadout(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint ship = ReadId(values, "ship", [](uint id) { return Archetype::GetShip(id); });
		EquipDescVector loadout;
		ReadId(values, "loadout", [&loadout](uint id) { return pub::GetLoadout(loadout, id) == 0 && !loadout.equip.empty(); });
		return ForPlayers(label, [ship, loadout](const Mission&, ClientId client) { Hk::Player::SetShip(client, ship, loadout); });
	}

	/**
	 * @brief Lets a player leave their group.
	 * @param client The player.
	 */
	static void LeaveGroup(const Mission&, ClientId client)
	{
		if (auto* group = CPlayerGroup::FromGroupID(Players.GetGroupID(client)))
			group->DelMember(client);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What players see and hear
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Reads Act_DisplayMsg.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDisplayMsg(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint text = values.ReadInteger();
		return ForPlayers(
		    label, [text](const Mission&, ClientId client) { pub::Player::DisplayMissionMessage(client, CreateText(text), MissionMessageType_Type1, false); });
	}

	/**
	 * @brief Reads Act_ChatMsg.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadChatMsg(Values& values)
	{
		const uint label = values.ReadName("the label");
		const std::wstring text = ToWide(values.ReadRest());
		if (text.empty())
			values.AddMistake("the text is missing.");
		return ForPlayers(label, [text](const Mission&, ClientId client) { PrintUserCmdText(client, text); });
	}

	/**
	 * @brief Reads Act_DebugMsg.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDebugMsg(Values& values)
	{
		const std::string text = values.ReadRest();
		return [text](const Mission& mission, const Member&) {
			const std::string message = std::format("{}: {}", mission.definition->nickname, text);
			Console::ConInfo(message);
			for (const auto client : std::views::keys(mission.players))
				PrintUserCmdText(client, ToWide(message));
		};
	}

	/**
	 * @brief Reads Act_PopUpDialog.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPopUpDialog(Values& values)
	{
		const uint name = values.ReadName("the name of the dialog");
		const uint label = values.ReadName("the label");
		const uint title = values.ReadInteger();
		const uint text = values.ReadInteger();
		uint buttons = 0;
		while (values.HasMore())
			buttons |= ReadButton(values);
		if (!buttons)
			buttons = CENTER_OK;
		return ForPlayers(label, [=](Mission& mission, ClientId client) {
			mission.popUps[client] = name;
			pub::Player::PopUpDialog(client, CreateText(title), CreateText(text), buttons);
		});
	}

	/**
	 * @brief Reads Act_PlayMusic.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPlayMusic(Values& values)
	{
		const auto readMusic = [&values] {
			const std::string name = ToLower(values.ReadText());
			return name.empty() || name == "default" || name == "none" ? 0 : CreateID(name.c_str());
		};
		const uint label = values.ReadName("the label");
		pub::Audio::Tryptich music;
		music.spaceMusic = readMusic();
		music.dangerMusic = readMusic();
		music.battleMusic = readMusic();
		music.overrideMusic = readMusic();
		music.crossFadeSeconds = values.ReadNumber();
		music.playOnce = values.ReadFlag();
		return ForPlayers(label, [music](Mission& mission, ClientId client) {
			pub::Audio::SetMusic(client, music);
			if (const auto player = mission.players.find(client); player != mission.players.end())
				player->second.hasMusic = music.spaceMusic || music.dangerMusic || music.battleMusic || music.overrideMusic;
		});
	}

	/**
	 * @brief Reads Act_PlaySoundEffect.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPlaySoundEffect(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint sound = values.ReadName("the sound");
		return ForPlayers(label, [sound](const Mission&, ClientId client) { pub::Audio::PlaySoundEffect(client, sound); });
	}

	/**
	 * @brief Reads Act_PlayNN.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadPlayNN(Values& values)
	{
		const uint label = values.ReadName("the label");
		const auto sounds = values.ReadNames();
		return ForPlayers(label, [sounds](const Mission&, ClientId client) {
			for (const uint sound : sounds)
				pub::Player::SendNNMessage(client, sound);
		});
	}

	/**
	 * @brief Reads Act_Mark.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadMark(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint name = values.ReadName("the name or the label of the target");
		const bool isMarked = values.ReadFlag();
		return ForPlayers(label, [name, isMarked](Mission& mission, ClientId client) {
			for (const auto& target : FindMembers(mission, name))
			{
				const uint object = GetSpaceId(target);
				const auto player = mission.players.find(client);
				if (!object || (target.isPlayer && target.id == client))
					continue;
				Hk::Player::MarkObj(client, object, isMarked ? 1 : 0);
				if (player == mission.players.end())
					continue;
				if (isMarked)
					player->second.marks.insert(object);
				else
					player->second.marks.erase(object);
			}
		});
	}

	/**
	 * @brief Reads an action that shows players the way.
	 * @param values The values.
	 * @param show Shows the way to a player.
	 * @return The action.
	 */
	static Action ReadWay(Values& values, const std::function<void(Mission&, ClientId, const Objective&)>& show)
	{
		const uint label = values.ReadName("the label");
		Objective objective;
		objective.text = values.ReadInteger();
		objective.system = values.ReadSystem();
		objective.position = values.ReadVector();
		objective.usesRoute = values.ReadFlag();
		const uint target = values.ReadOptionalName();
		return ForPlayers(label, [objective, target, show](Mission& mission, ClientId client) {
			Objective current = objective;
			current.object = FindObject(mission, target);
			show(mission, client, current);
		});
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Things in space
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Reads an action that creates NPCs.
	 * @param part What kind of name the first value is.
	 * @param spawn Creates them, and returns the ship that gets the orders.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSpawn(Part part, uint (*spawn)(Mission&, uint, const std::optional<Vector>&, const std::optional<Vector>&), Values& values)
	{
		const uint name = values.ReadPart(part);
		const uint orders = values.ReadOrders();
		const auto position = values.ReadOptionalVector();
		const auto rotation = values.ReadOptionalVector();
		return [=](Mission& mission, const Member&) {
			if (const uint ship = spawn(mission, name, position, rotation); ship && orders)
				GiveOrders(mission, ship, orders);
		};
	}

	/**
	 * @brief Reads Act_SpawnSolar.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSpawnSolar(Values& values)
	{
		const uint name = values.ReadPart(Part::Solar);
		const auto position = values.ReadOptionalVector();
		const auto rotation = values.ReadOptionalVector();
		return [=](Mission& mission, const Member&) {
			SpawnSolar(mission, name, position, rotation);
		};
	}

	/**
	 * @brief Reads Act_GiveObjList.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadGiveObjList(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint orders = values.ReadOrders();
		return ForObjects(name, false, [orders](Mission& mission, uint object) { GiveOrders(mission, object, orders); });
	}

	/**
	 * @brief Reads Act_Destroy.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDestroy(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool isExplosion = values.ReadOneOf<bool>({{"explode", true}, {"silent", false}}, false);
		return [=](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				const uint object = GetSpaceId(member);
				if (!object)
					continue;
				// The ship of a player can't just disappear, because the player would be nowhere then
				const bool explodes = isExplosion || member.isPlayer;
				if (explodes)
					global->attacks[object] = {{}, true};
				pub::SpaceObj::Destroy(object, explodes ? DestroyType::FUSE : DestroyType::VANISH);
			}
		};
	}

	/**
	 * @brief Reads Act_Invulnerable.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadInvulnerable(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool byOthers = values.ReadFlag();
		const bool byPlayers = values.ReadFlag();
		const float loss = values.ReadNumber();
		if (loss < 0 || loss >= 1)
			values.AddMistake("the part of the hit points that can be lost has to be at least 0 and less than 1.");
		return ForObjects(name, false, [=](const Mission&, uint object) { pub::SpaceObj::SetInvincible2(object, byOthers, byPlayers, loss); });
	}

	/**
	 * @brief Reads Act_SetLifeTime.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetLifeTime(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const float seconds = values.ReadNumber(1);
		return ForObjects(name, false, [seconds](const Mission&, uint object) { SetLifeTime(object, seconds); });
	}

	/**
	 * @brief Finds the reputation of a player or of something in space.
	 * @param member The player or the object.
	 * @return The reputation, or 0 if there is none.
	 */
	static int GetReputation(const Member& member)
	{
		int reputation = 0;
		if (member.isPlayer)
			pub::Player::GetRep(member.id, reputation);
		else if (Exists(member.id))
			pub::SpaceObj::GetRep(member.id, reputation);
		return reputation;
	}

	/**
	 * @brief Reads Act_SetVibe.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetVibe(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint target = values.ReadName("the name or the label of the other one");
		const float attitude = std::clamp(values.ReadNumber(), -1.0f, 1.0f);
		return [=](const Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				for (const auto& other : FindMembers(mission, target, activator))
				{
					const int from = GetReputation(member);
					const int to = GetReputation(other);
					if (from && to && from != to)
						pub::Reputation::SetAttitude(from, to, attitude);
				}
			}
		};
	}

	/**
	 * @brief Reads Act_LightFuse.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLightFuse(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint fuse = ReadId(values, "fuse", [](uint id) { return Hk::Admin::GetFuseFromID(id); });
		const float start = std::clamp(values.ReadNumber(), 0.0f, 1.0f);
		const float lifetime = values.ReadNumber(-1);
		return ForObjects(name, true, [=](const Mission&, uint object) {
			IObjInspectImpl* inspect = nullptr;
			uint unknown = 0;
			if (GetShipInspect(object, inspect, unknown))
				Hk::Admin::LightFuse(reinterpret_cast<IObjRW*>(inspect), fuse, start, lifetime);
		});
	}

	/**
	 * @brief Reads Act_UnlightFuse.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadUnlightFuse(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint fuse = ReadId(values, "fuse", [](uint id) { return Hk::Admin::GetFuseFromID(id); });
		return ForObjects(name, true, [fuse](const Mission&, uint object) {
			IObjInspectImpl* inspect = nullptr;
			uint unknown = 0;
			if (GetShipInspect(object, inspect, unknown))
				Hk::Admin::UnLightFuse(reinterpret_cast<IObjRW*>(inspect), fuse);
		});
	}

	/**
	 * @brief Reads Act_Cloak.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadCloak(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool isCloaked = values.ReadFlag();
		return ForObjects(name, false, [isCloaked](const Mission&, uint id) {
			auto* object = ::FindObject(id);
			auto* cloak = object ? GetEquipment(*object).FindFirst(CEquip::CloakingDevice) : nullptr;
			if (!cloak)
				return;

			// Shields would give it away, because players see them when they are hit
			const auto change = [&](CEquip* equipment, bool isOn) {
				if (!equipment || equipment->IsActive() == isOn)
					return;
				equipment->Activate(isOn);
				XActivateEquip packet {id, equipment->GetID(), isOn};
				for (uint client = 1; client <= MAX_CLIENT_ID; client++)
				{
					uint system = 0;
					if (IsPlaying(client) && pub::Player::GetSystem(client, system) == 0 && system == object->iSystem)
						hookClient->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, packet);
				}
			};
			change(cloak, isCloaked);
			change(GetEquipment(*object).FindFirst(CEquip::Shield), !isCloaked);
		});
	}

	/**
	 * @brief Reads Act_Relocate.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadRelocate(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint system = values.ReadSystem(true);
		const Vector position = values.ReadVector();
		const auto rotation = values.ReadOptionalVector();
		return [=](const Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				const uint object = GetSpaceId(member);
				if (!FindShip(object)) // Solars can't move
					continue;
				Vector place;
				Matrix orientation;
				pub::SpaceObj::GetLocation(object, place, orientation);
				if (rotation)
					orientation = EulerMatrix(*rotation);
				if (!member.isPlayer)
					pub::SpaceObj::Relocate(object, system, position, orientation);
				else if (FindShip(object)->iSystem == system)
					Hk::Player::RelocateClient(member.id, position, orientation);
			}
		};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Docks
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds a dock of a solar or a ship by the name of its hardpoint.
	 * @param object The solar or the ship.
	 * @param hardpoint The hardpoint, in lower case.
	 * @return The number of the dock, or nothing if there is none.
	 */
	static std::optional<int> FindDock(uint object, const std::string& hardpoint)
	{
		const auto* station = ::FindObject(object);
		if (!station)
			return std::nullopt;
		const auto& docks = static_cast<const Archetype::EqObj*>(station->get_archetype())->dockInfo;
		for (size_t i = 0; i < docks.size(); i++)
		{
			if (docks[i].hardpoint && ToLower(std::string(docks[i].hardpoint)) == hardpoint)
				return static_cast<int>(i);
		}
		return std::nullopt;
	}

	/**
	 * @brief Reads Act_LockDock.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLockDock(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint name = values.ReadName("the name of the station");
		const bool isLocked = values.ReadOneOf<bool>({{"lock", true}, {"unlock", false}}, false);
		return ForPlayers(label, [name, isLocked](Mission& mission, ClientId client) {
			const auto player = mission.players.find(client);
			const uint station = FindObject(mission, name);
			if (player == mission.players.end() || !station)
				return;
			if (isLocked)
				player->second.lockedDocks.insert(station);
			else
				player->second.lockedDocks.erase(station);
		});
	}

	/**
	 * @brief Reads Act_DockInstant.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDockInstant(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint name = values.ReadName("the name of the station");
		const std::string hardpoint = ToLower(values.ReadText());
		return ForPlayers(label, [name, hardpoint](const Mission& mission, ClientId client) {
			const uint station = FindObject(mission, name);
			const uint ship = GetSpaceId({true, client});
			const auto dock = FindDock(station, hardpoint);
			if (ship && dock)
				pub::SpaceObj::InstantDock(ship, station, *dock);
		});
	}

	/**
	 * @brief Reads Act_SetDockState.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetDockState(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const std::string hardpoint = ToLower(values.ReadText());
		const bool isOpen = values.ReadOneOf<bool>({{"opened", true}, {"closed", false}}, false);
		return ForObjects(name, false, [hardpoint, isOpen](const Mission&, uint object) {
			if (const auto dock = FindDock(object, hardpoint))
				pub::SpaceObj::Activate(object, isOpen, *dock);
		});
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// All of them
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Reads an action that gives a label to somebody, or takes it.
	 * @param change What it does.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLabel(void (*change)(Mission&, const Member&, uint), Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint label = values.ReadName("the new label");
		return [=](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
				change(mission, member, label);
		};
	}

	using ActionReader = std::function<Action(Values&)>;

	/**
	 * @brief Creates the reader for messages on the radio.
	 * @param read Reads the message.
	 * @return The reader.
	 */
	static ActionReader ReaderOfComm(Comm (*read)(Values&))
	{
		return [read](Values& values) -> Action {
			const Comm comm = read(values);
			return [comm](Mission& mission, const Member& activator) {
				SendComm(mission, comm, activator);
			};
		};
	}

	Action ReadAction(const std::string& name, Values& values)
	{
		static const std::map<std::string, ActionReader> readers = {
		    // Triggers and missions
		    {"acttrig", std::bind_front(ReadTrigger, ActivateTrigger, false)},
		    {"deacttrig", std::bind_front(ReadTrigger, DeactivateTrigger, false)},
		    {"acttrigbranch", std::bind_front(ReadTrigger, ActivateTrigger, true)},
		    {"deacttrigbranch", std::bind_front(ReadTrigger, DeactivateTrigger, true)},
		    {"actmsntrig", std::bind_front(ReadMsnTrigger, ActivateTrigger)},
		    {"deactmsntrig", std::bind_front(ReadMsnTrigger, DeactivateTrigger)},
		    {"actmsn", ReadActMsn},
		    {"terminatemsn",
		        [](Values&) -> Action {
			        return [](Mission& mission, const Member&) {
				        mission.isOver = true;
			        };
		        }},
		    {"setmsnresult",
		        [](Values& all) -> Action {
			        const bool isSuccess = all.ReadOneOf<bool>({{"success", true}, {"failure", false}}, false);
			        return [isSuccess](Mission& mission, const Member&) {
				        mission.hasSucceeded = isSuccess;
			        };
		        }},
		    {"leavemsn", ReadLeaveMsn},
		    {"addlabel", std::bind_front(ReadLabel, AddLabel)},
		    {"removelabel", std::bind_front(ReadLabel, RemoveLabel)},

		    // Players
		    {"addcargo", ReadAddCargo},
		    {"removecargo", ReadRemoveCargo},
		    {"adjacct", ReadAdjAcct},
		    {"adjrep", ReadAdjRep},
		    {"setshipandloadout", ReadSetShipAndLoadout},
		    {"leavegroup", [](Values& all) { return ForPlayers(all.ReadName("the label"), LeaveGroup); }},

		    // What players see and hear
		    {"displaymsg", ReadDisplayMsg},
		    {"chatmsg", ReadChatMsg},
		    {"debugmsg", ReadDebugMsg},
		    {"popupdialog", ReadPopUpDialog},
		    {"playmusic", ReadPlayMusic},
		    {"playsoundeffect", ReadPlaySoundEffect},
		    {"playnn", ReadPlayNN},
		    {"mark", ReadMark},
		    {"nnpath", [](Values& all) { return ReadWay(all, SetWaypoints); }},
		    {"setnnobj", [](Values& all) { return ReadWay(all, SetObjective); }},
		    {"sendcomm", ReaderOfComm(ReadComm)},
		    {"ethercomm", ReaderOfComm(ReadEtherComm)},
		    {"startdialog",
		        [](Values& all) -> Action {
			        const uint dialog = all.ReadPart(Part::Dialog);
			        return [dialog](Mission& mission, const Member& activator) {
				        StartDialog(mission, dialog, activator);
			        };
		        }},

		    // Things in space
		    {"spawnsolar", ReadSpawnSolar},
		    {"spawnship", std::bind_front(ReadSpawn, Part::Npc, SpawnShip)},
		    {"spawnformation", std::bind_front(ReadSpawn, Part::Formation, SpawnFormation)},
		    {"giveobjlist", ReadGiveObjList},
		    {"destroy", ReadDestroy},
		    {"invulnerable", ReadInvulnerable},
		    {"setlifetime", ReadSetLifeTime},
		    {"setvibe", ReadSetVibe},
		    {"lightfuse", ReadLightFuse},
		    {"unlightfuse", ReadUnlightFuse},
		    {"cloak", ReadCloak},
		    {"relocate", ReadRelocate},

		    // Docks
		    {"lockdock", ReadLockDock},
		    {"dockinstant", ReadDockInstant},
		    {"setdockstate", ReadSetDockState},
		};
		const auto reader = readers.find(name);
		if (reader == readers.end())
		{
			values.AddMistake(std::format("there is no action with the name 'Act_{}'.", name));
			return nullptr;
		}
		return reader->second(values);
	}
} // namespace Plugins::Missions
