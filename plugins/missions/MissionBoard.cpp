#include "Missions.hpp"

/** @brief Offers missions on the mission boards of bases. */
namespace Plugins::Missions
{
	/** @brief The first part of the packet with an offer. After it come three texts and the reward. */
	struct OfferPacket final
	{
		uint mission = 0;
		uint base = 0;
		uint number = 0;
		uint unknown = 2;
		uint type = 0;
	};

#pragma pack(push, 1)
	/** @brief The packet with the answer to a player who has accepted an offer. */
	struct AnswerPacket final
	{
		uint number = 0;
		uint base = 0;
		bool isAccepted = false;
		ushort text = 0; // why not
		uint unknown = 0;
	};
#pragma pack(pop)
	static_assert(sizeof(AnswerPacket) == 15);

	/**
	 * @brief Finds the number that an offer has for the client. The game counts its own missions from 1.
	 * @param definition The mission.
	 * @return The number.
	 */
	static uint GetNumber(const Definition& definition)
	{
		const auto place = std::ranges::find_if(global->definitions, [&](const auto& other) { return &other == &definition; });
		return UINT_MAX - static_cast<uint>(std::distance(global->definitions.begin(), place));
	}

	/**
	 * @brief Tells the players on the bases of a mission that it is not offered any more.
	 * @param definition The mission.
	 */
	static void RemoveFromBoards(const Definition& definition)
	{
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			uint base = 0;
			if (IsPlaying(client))
				pub::Player::GetBase(client, base);
			if (definition.offer.bases.contains(base))
				hookClient->Send_FLPACKET_SERVER_GFDESTROYMISSIONCOMPUTER(client, base, GetNumber(definition));
		}
	}

	/** @brief Offers a mission on the boards of its bases. */
	void OfferMission(const Definition& definition, float delay)
	{
		global->offers[&definition] = GetNow() + static_cast<mstime>(1000 * std::max(0.0f, delay));
	}

	/** @brief Offers a mission again after it is over, if it should be. */
	void OfferAgain(const Mission& mission)
	{
		const Offer& offer = mission.definition->offer;
		if (!mission.isFromBoard || offer.reoffer == Reoffer::Never || (offer.reoffer == Reoffer::OnSuccess && !mission.hasSucceeded) ||
		    (offer.reoffer == Reoffer::OnFail && mission.hasSucceeded))
			return;
		OfferMission(*mission.definition, offer.reofferDelay);
	}

	/**
	 * @brief Checks whether a player can see an offer.
	 * @param definition The mission.
	 * @param client The player.
	 * @param base The base where they are.
	 * @return True if that is the case.
	 */
	static bool IsVisible(const Definition& definition, ClientId client, uint base)
	{
		constexpr float LOWEST_REPUTATION = -0.2f; // The same as for the missions of the game
		const Offer& offer = definition.offer;
		const auto entry = global->offers.find(&definition);
		if (!offer.bases.contains(base) || entry == global->offers.end() || GetNow() < entry->second)
			return false;

		uint ship = 0;
		pub::Player::GetShipID(client, ship);
		if (!offer.ships.empty() && !offer.ships.contains(ship))
			return false;

		float reputation = 0;
		if (const auto faction = FindFaction(offer.faction))
			pub::Reputation::GetGroupFeelingsTowards(Players[client].iReputation, *faction, reputation);
		return reputation > LOWEST_REPUTATION;
	}

	/**
	 * @brief Finds the missions that a player can see on the board of a base.
	 * @param client The player.
	 * @param base The base.
	 * @return The missions with their numbers on the board.
	 */
	static std::map<uint, const Definition*> FindOffers(ClientId client, uint base)
	{
		std::map<uint, const Definition*> offers;
		uint number = global->lastNumbers[base];
		for (const auto& definition : global->definitions)
		{
			// Each one always has the same number, even if others can't be seen any more
			if (!definition.offer.bases.contains(base))
				continue;
			number++;
			if (IsVisible(definition, client, base))
				offers[number] = &definition;
		}
		return offers;
	}

	/**
	 * @brief Adds a text to a packet.
	 * @param packet The packet.
	 * @param text The text.
	 */
	static void Append(std::vector<char>& packet, const FmtStr& text)
	{
		constexpr uint LONGEST_TEXT = 1024;
		std::array<char, LONGEST_TEXT> data {};
		const int size = text.flatten(data.data(), LONGEST_TEXT);
		packet.insert(packet.end(), data.begin(), data.begin() + std::clamp(size, 0, static_cast<int>(LONGEST_TEXT)));
	}

	/**
	 * @brief Sends a mission to a player who looks at a mission board.
	 * @param client The player.
	 * @param base The base.
	 * @param number The number on the board.
	 * @param definition The mission.
	 */
	static void SendOffer(ClientId client, uint base, uint number, const Definition& definition)
	{
		constexpr uint SYSTEM_TEXT = 1844;
		constexpr uint FACTION_TEXT = 1834;
		constexpr uint DESCRIPTION = 327681; // "%F0 %F1"
		constexpr uint REWARD = 327682;
		const Offer& offer = definition.offer;
		const OfferPacket start {.mission = GetNumber(definition), .base = base, .number = number, .type = offer.type};
		const auto* bytes = reinterpret_cast<const char*>(&start);
		std::vector<char> packet(bytes, bytes + sizeof(start));

		FmtStr system(SYSTEM_TEXT, nullptr);
		system.append_system(offer.system);
		Append(packet, system);

		uint nameOfGroup = 0;
		if (const auto group = FindFaction(offer.faction))
			pub::Reputation::GetGroupName(*group, nameOfGroup);
		FmtStr faction(FACTION_TEXT, nullptr);
		faction.append_string(nameOfGroup);
		Append(packet, faction);

		FmtStr reward(REWARD, nullptr);
		reward.append_int(offer.reward);
		FmtStr description(DESCRIPTION, nullptr);
		description.append_fmt_str(reward);
		description.append_fmt_str(CreateText(offer.description));
		Append(packet, description);

		const auto* money = reinterpret_cast<const char*>(&offer.reward);
		packet.insert(packet.end(), money, money + sizeof(offer.reward));
		hookClient->Send_FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER(client, packet.data(), packet.size());
	}

	/** @brief Called when the server has sent a mission of the game for the mission board. */
	void AfterSendOffer(ClientId&, void*& offer, uint& size)
	{
		if (global->definitions.empty() || !offer || size < sizeof(OfferPacket))
			return;
		OfferPacket packet;
		memcpy(&packet, offer, sizeof(packet));
		const bool isOurs = packet.mission > UINT_MAX - global->definitions.size();
		if (!isOurs)
			global->lastNumbers[packet.base] = std::max(global->lastNumbers[packet.base], packet.number);
	}

	/** @brief Called before the list of a mission board is complete. */
	void CompleteBoard(ClientId& client, uint& base)
	{
		if (global->definitions.empty() || !IsPlaying(client))
			return;
		for (const auto& [number, definition] : FindOffers(client, base))
			SendOffer(client, base, number, *definition);
	}

	/**
	 * @brief Tells a player whether they get the mission.
	 * @param client The player.
	 * @param base The base.
	 * @param number The number on the board.
	 * @param reason The text that explains why not, or 0 if they get it.
	 */
	static void SendAnswer(ClientId client, uint base, uint number, ushort reason)
	{
		AnswerPacket packet {.number = number, .base = base, .isAccepted = reason == 0, .text = reason};
		hookClient->Send_FLPACKET_SERVER_GFMISSIONVENDORACCEPTANCE(client, &packet, sizeof(packet));
	}

	/**
	 * @brief Starts a mission from the board, with a player and their group.
	 * @param definition The mission.
	 * @param client The player.
	 * @param group All players of the group.
	 */
	static void StartForGroup(const Definition& definition, ClientId client, const std::set<uint>& group)
	{
		global->offers.erase(&definition);
		RemoveFromBoards(definition);
		Mission* mission = StartMission(definition);
		if (!mission)
			return;
		mission->isFromBoard = true;
		AddLabel(*mission, {true, client}, CreateID("initial_player"));
		for (const uint member : group)
		{
			AddLabel(*mission, {true, member}, CreateID("players"));
			pub::Player::SetMsnID(member, mission->id, client, false, 0);
		}
	}

	/**
	 * @brief Checks whether a player has got one of our missions from a board.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool HasMissionFromBoard(ClientId client)
	{
		return std::ranges::any_of(global->missions, [client](const Mission& mission) { return mission.isFromBoard && mission.players.contains(client); });
	}

	/**
	 * @brief Checks whether a number on a board belongs to one of our missions, even if it is not offered any more.
	 * @param base The base.
	 * @param number The number.
	 * @return True if that is the case.
	 */
	static bool IsOurNumber(uint base, uint number)
	{
		const uint last = global->lastNumbers[base];
		const auto count = std::ranges::count_if(global->definitions, [base](const auto& definition) { return definition.offer.bases.contains(base); });
		return number > last && number <= last + static_cast<uint>(count);
	}

	/** @brief Called when a player answers to an offer. */
	void MissionResponse(uint& number, ulong& origin, bool& isAccepted, ClientId& client)
	{
		constexpr ulong MISSION_BOARD = 2;
		constexpr ushort HAS_MISSION = 1840;
		constexpr ushort NOT_AVAILABLE = 902;
		uint base = 0;
		if (global->definitions.empty() || !isAccepted || origin != MISSION_BOARD || !IsPlaying(client))
			return;
		pub::Player::GetBase(client, base);

		std::set<uint> group {client};
		for (const auto& member : Hk::Player::GetGroupMembers(client).value_or(std::vector<GroupMember> {}))
			group.insert(member.client);
		if (!IsOurNumber(base, number) && std::ranges::none_of(group, HasMissionFromBoard)) // The game takes care of its own missions
			return;
		const bool isBusy = std::ranges::any_of(group, [](ClientId member) {
			uint mission = 0;
			pub::Player::GetMsnID(member, mission);
			return mission || HasMissionFromBoard(member);
		});

		global->returnCode = ReturnCode::SkipFunctionCall;
		const auto offers = FindOffers(client, base);
		const auto offer = offers.find(number);
		if (isBusy)
			SendAnswer(client, base, number, HAS_MISSION);
		else if (offer == offers.end())
			SendAnswer(client, base, number, NOT_AVAILABLE);
		else
		{
			SendAnswer(client, base, number, 0);
			StartForGroup(*offer->second, client, group);
		}
	}

	/** @brief Called when a player gives up their mission. */
	void AbortMission(ClientId& client, uint&)
	{
		for (auto& mission : global->missions)
		{
			if (!mission.isFromBoard || !mission.players.contains(client))
				continue;
			RemovePlayer(mission, client);
			global->returnCode = ReturnCode::SkipFunctionCall;
			return;
		}
	}
} // namespace Plugins::Missions
