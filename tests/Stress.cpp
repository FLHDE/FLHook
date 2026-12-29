#include "Test.hpp"
#include "Commands/Commands.hpp"

#include <iostream>
#include <Psapi.h>
#include <random>

// Lets players do random things for a long time while all plugins are loaded, to find crashes and memory that is never freed. See "Running the Tests" in
// docs/CONTRIBUTING.md.

/** @brief Settings that let the plugins do something. The others have their default settings. */
static const std::map<std::string, std::string> SETTINGS = {
    {"arena", R"({"base": "li03_01_base"})"},
    {"carrier", R"({"ships": [{"ship": "ge_fighter", "slots": 3, "interior": "li03_01_base", "dockPosition": {"x": 0, "y": -50, "z": 0}}]})"},
    {"cloak", R"({"devices": [{"item": "", "cooldown": 5}]})"},
    {"community_goals", R"({"cargoGoals": {"Gold for Manhattan": {"base": "li01_01_base", "item": "commodity_gold", "amount": 1000000}},
		"npcGoals": {"Rogues in New York": {"system": "li01", "sector": "", "faction": "fc_x_grp", "amount": 1000000}}})"},
    {"crafting", R"({"recipes": {"commodity_gold": {"parts": {"commodity_food": 2, "commodity_diamonds": 1}, "amount": 3}}})"},
    {"daily_tasks", R"({"goodsToBuy": {"commodity_gold": {"minimum": 1, "maximum": 3}}, "goodsToSell": {}})"},
    {"docking_rules", R"({"rules": [{"gatesAndHoles": ["li01_to_li03_hole"], "item": "commodity_h_fuel", "itemUse": "Pay", "amount": 1}]})"},
    {"hangar", R"({"cost": 10})"},
    {"hull_regeneration", R"({"equipment": {"power": {"lightFighters": 1}}, "npcShips": {"ge_fighter": 1}, "stations": {"largestation1": 1}})"},
    {"jump_drive", R"({"drives": {"power": {"fuelAmount": 0, "chargeTime": 3, "cooldown": 3, "range": 100000, "usesGates": true}}, "minimumHull": 0})"},
    {"loot_tables", R"({"tables": [{"triggerItem": "power", "fromPlayers": true, "rolls": 2, "drops": [{"item": "commodity_gold", "count": 3, "weight": 1}]},
		{"triggerItem": "", "fromPlayers": false, "fromNpcs": true, "rolls": 1, "drops": [{"item": "commodity_food", "count": 5, "weight": 1}]}]})"},
    {"npc_control", R"({"npcs": {"guard": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "li_n_grp", "pilot": "pilot_pirate_ace"},
		"rogue": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace"}},
		"fleets": {"fleet": {"guard": 1, "rogue": 2}}})"},
    {"repair_guns", R"({"guns": {"co_repair_turret01": 5}})"},
    {"reputation_rules", R"({"shareWithGroup": true, "shareDistance": 5000})"},
    {"solar_control",
        R"({"solars": {"station": {"archetype": "largestation1", "faction": "li_n_grp", "nameId": 1}}, "formations": {"stations": [{"solar": "station"}]}})"},
    {"system_sensor", R"({"sensors": [{"system": "li01", "equipment": "power", "network": 1}, {"system": "li03", "equipment": "power", "network": 1}]})"},
    {"wardrobe", R"({"heads": {"Trent": "li_trent_head"}, "bodies": {}})"},
    {"wave_defence", R"({"pause": 5, "battlefields": [{"system": "li01", "position": {"x": 0, "y": 0, "z": 10000}, "waves": [
		{"npcs": {"guard": 1}, "npcsPerPlayer": {"guard": 1}, "solars": {}, "reward": 500},
		{"npcs": {}, "npcsPerPlayer": {}, "solars": {"station": 1}, "reward": 700}]}]})"},
};

static std::ofstream history; // what the players did since the last break, in case that the server crashes

/**
 * @brief Finds the DLL and the place in it that belongs to an address.
 * @param address The address.
 * @return Both.
 */
static std::string Describe(const void* address)
{
	HMODULE module = nullptr;
	std::array<char, MAX_PATH> file {};
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<const char*>(address), &module);
	GetModuleFileNameA(module, file.data(), file.size());
	return std::format("{}+{:#x}", std::filesystem::path(file.data()).filename().string(), static_cast<const char*>(address) - reinterpret_cast<char*>(module));
}

/**
 * @brief Writes down where an exception comes from, also if somebody takes care of it.
 * @param exception The exception.
 * @return That somebody else has to take care of it.
 */
static LONG CALLBACK NoteException(EXCEPTION_POINTERS* exception)
{
	const auto& record = *exception->ExceptionRecord;
	if (!history.is_open() || record.ExceptionCode < 0xC0000000)
		return EXCEPTION_CONTINUE_SEARCH;
	history << std::format("  exception {:#x} at {}, called by", record.ExceptionCode, Describe(record.ExceptionAddress));

	// The game does not store where the last function began, so every address on the stack that is in a DLL could be a call
	const auto* stack = reinterpret_cast<void* const*>(exception->ContextRecord->Esp);
	int count = 0;
	for (int i = 0; i < 1500 && count < 40; i++)
	{
		MEMORY_BASIC_INFORMATION memory {};
		if (IsBadReadPtr(stack + i, sizeof(void*)) || !VirtualQuery(stack[i], &memory, sizeof(memory)) || memory.Type != MEM_IMAGE ||
		    !(memory.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
			continue;
		history << " " << Describe(stack[i]);
		count++;
	}
	history << '\n';
	return EXCEPTION_CONTINUE_SEARCH;
}

/** @brief Players who do random things on the server. */
class Crowd
{
	static constexpr size_t MOST_PLAYERS = 8;

	std::mt19937 random_;
	std::vector<std::unique_ptr<Player>> players_;
	std::set<uint> inTunnel_;    // between two systems. Their games send nothing then.
	std::map<uint, uint> ships_; // the ship that the server has given to each player
	std::map<std::string, int> errors_;
	size_t knownErrors_ = 0; // when the last break ended
	size_t consoleSize_ = 0; // of everything that the tests keep of the console
	int names_ = 0;
	int steps_ = 0;

	/**
	 * @brief Chooses a number.
	 * @param lowest The lowest one that is possible.
	 * @param highest The highest one.
	 * @return The number.
	 */
	int Choose(int lowest, int highest) { return std::uniform_int_distribution(lowest, highest)(random_); }

	/**
	 * @brief Chooses one of several things.
	 * @param all The things.
	 * @return One of them.
	 */
	template<typename T>
	const T& ChooseFrom(const std::vector<T>& all)
	{
		return all[Choose(0, static_cast<int>(all.size()) - 1)];
	}

	/**
	 * @brief Writes down what happens next.
	 * @param text What it is.
	 */
	void Note(const std::wstring& text) { history << steps_ << " " << ToNarrow(text) << '\n'; }

	/**
	 * @brief Creates a text for the chat.
	 * @return The text.
	 */
	std::wstring CreateText()
	{
		static const std::vector<std::wstring> texts {
		    L"Hello", L"<b>&lt;\"'&</b>", L"#t #c #p", std::wstring(200, L'x'), L"\u041F\u0440\u0438\u0432\u0435\u0442", L"/", L"%s%n%d {}", L" "};
		return ChooseFrom(texts);
	}

	/**
	 * @brief Finds something that could be an argument of a command.
	 * @param argument The name of the argument, for example "amount".
	 * @return What is typed.
	 */
	std::wstring CreateArgument(const std::wstring& argument)
	{
		static const std::vector<std::pair<std::wstring, std::vector<std::wstring>>> examples = {
		    {L"npc name", {L"guard", L"rogue"}},
		    {L"fleet", {L"fleet"}},
		    {L"solar", {L"station"}},
		    {L"formation", {L"stations"}},
		    {L"mission", {L"rescue", L"bounty", L"escort", L"mission_01a"}},
		    {L"trigger", {L"start", L"attack", L"arrived", L"lost"}},
		    {L"on/off", {L"on", L"off"}},
		    {L"base", {L"li01_01_base", L"Newark Station", L"li03_01_base"}},
		    {L"system", {L"li01", L"li02", L"li03"}},
		    {L"item", {L"commodity_gold", L"power", L"commodity_diamonds"}},
		    {L"good", {L"commodity_gold", L"commodity_food"}},
		    {L"faction", {L"li_n_grp", L"fc_x_grp"}},
		    {L"none/", {L"none", L"equipment", L"consumables", L"all"}},
		    {L"plugin", {L"missions", L"carrier", L"npc_control", L"cloak", L"wave_defence", L"insurance", L"chat"}},
		};
		if (Choose(0, 30) == 0)
			return CreateText();
		for (const auto* name : {L"player", L"character", L"name"})
		{
			if (argument.find(name) != std::wstring::npos && argument.find(L"npc") == std::wstring::npos)
				return ChooseFrom(players_)->name;
		}
		for (const auto& [part, possible] : examples)
		{
			if (argument.find(part) != std::wstring::npos)
				return ChooseFrom(possible);
		}
		if (argument.find(L"message") != std::wstring::npos)
			return CreateText();
		static const std::vector<std::wstring> numbers {L"0", L"1", L"1", L"1", L"2", L"3", L"10", L"100", L"5000", L"-1", L"4000000000", L"0.5"};
		return ChooseFrom(numbers);
	}

	/**
	 * @brief Creates a command with arguments.
	 * @param syntax The command. The optional arguments are in [ ].
	 * @return What is typed.
	 */
	std::wstring CreateCommand(const std::wstring& syntax)
	{
		std::wstring text;
		for (size_t i = 0; i < syntax.size(); i++)
		{
			if (syntax[i] != L'<' && syntax[i] != L'[')
			{
				text += syntax[i];
				continue;
			}
			const auto end = syntax.find(syntax[i] == L'<' ? L'>' : L']', i);
			if (syntax[i] == L'<' || Choose(0, 1))
				text += CreateArgument(syntax.substr(i + 1, end - i - 1));
			i = end;
		}
		return text;
	}

	/**
	 * @brief Creates one of several commands.
	 * @param commands The commands.
	 * @param skipped Those that are left out.
	 * @return What is typed.
	 */
	std::wstring CreateCommand(const CommandList& commands, const std::set<std::wstring>& skipped = {})
	{
		std::vector<std::wstring> all;
		for (const auto* command : commands)
		{
			if (!skipped.contains(command->names.front()))
				all.push_back(command->Syntax());
		}
		return CreateCommand(ChooseFrom(all));
	}

	/** @brief Lets an admin do something. Commands that would end the test are left out. */
	void RunAdminCommand()
	{
		static const std::set<std::wstring> skipped {L"shutdown",
		    L"restart",
		    L"ban",
		    L"tempban",
		    L"unban",
		    L"loadplugin",
		    L"loadplugins",
		    L"unloadplugin",
		    L"unloadplugins",
		    L"deletechar",
		    L"rename",
		    L"kickban",
		    L"setaccmovecode",
		    L"smiteall"};
		const auto text = CreateCommand(GetAdminCommands(), skipped);
		Note(L"admin: " + text);
		(void)RunAsAdmin(text);
	}

	/**
	 * @brief Lets a player write something in the chat.
	 * @param player The player.
	 * @param text The text.
	 */
	void Write(const Player& player, const std::wstring& text)
	{
		const std::vector<uint> targets {
		    SpecialChatIds::SYSTEM, SpecialChatIds::SYSTEM, SpecialChatIds::UNIVERSE, SpecialChatIds::GROUP, ChooseFrom(players_)->client};
		Note(player.name + L" writes " + text);
		std::array<char, 0x1000> data {};
		uint size = 0;
		(void)Hk::Message::FMsgEncodeXML(L"<TEXT>" + XMLText(text) + L"</TEXT>", data.data(), data.size(), size);
		IServerImplHook::SubmitChat({player.client}, size, data.data(), {ChooseFrom(targets)}, -1);
	}

	/**
	 * @brief Finds something in space that can be selected or hit.
	 * @param client Who selects it. Their own ship is left out.
	 * @return The ID, or 0 if there is nothing.
	 */
	uint FindTarget(uint client)
	{
		std::vector<uint> targets;
		const uint ship = Players[client].shipId;
		for (const auto kind : {CObject::CSHIP_OBJECT, CObject::CSOLAR_OBJECT})
		{
			for (const auto* object = CObject::FindFirst(kind); object; object = CObject::FindNext())
			{
				const auto* target = static_cast<const CSimple*>(object);
				if (target->get_id() != ship && target->iSystem == Players[client].systemId && pub::SpaceObj::ExistsAndAlive(target->get_id()) == 0)
					targets.push_back(target->get_id());
			}
		}
		return targets.empty() ? 0 : ChooseFrom(targets);
	}

	/**
	 * @brief Lets somebody in space do something.
	 * @param player The player.
	 */
	void ActInSpace(const Player& player)
	{
		const uint client = player.client;
		const uint ship = Players[client].shipId;
		const uint target = FindTarget(client);
		const int action = Choose(0, 19);
		if (action < 6)
		{
			const Vector position {static_cast<float>(Choose(-3000, 3000)), 0, static_cast<float>(Choose(-3000, 3000))};
			Note(player.name + L" flies");
			player.SendPosition(position, EulerMatrix({0, static_cast<float>(Choose(-180, 180)), 0}));
		}
		else if (action < 11 && target)
		{
			Note(player.name + L" selects " + std::to_wstring(target));
			player.Target(target);
		}
		else if (action < 17 && target && FindShip(target))
		{
			Note(player.name + L" shoots at " + std::to_wstring(target));
			(void)player.Shoot(target, static_cast<float>(Choose(1, 600)));
		}
		else if (action == 17)
		{
			const auto base = CreateArgument(L"base");
			Note(player.name + L" lands on " + base);
			(void)RunAsAdmin(L"beam " + player.name + L" " + base);
			Wait(1); // nobody can type the next command before the ship is gone
		}
		else if (action == 18)
		{
			static const std::vector<std::string> gates {"li01_to_li03", "li03_to_li01", "li01_to_li03_hole", "li03_to_li01_hole"};
			const uint gate = CreateID(ChooseFrom(gates).c_str());
			uint system = 0;
			pub::SpaceObj::GetSystem(gate, system);
			if (system != Players[client].systemId)
				return;
			Note(player.name + L" jumps");
			CallPluginsAfter(HookedCall::IEngine__DockCall, std::as_const(ship), std::as_const(gate), 0, PROCEED_DOCK);
			if (GetShip(player) == ship)
				(void)Hk::Player::InstantDock(client, gate);
		}
		else if (action == 19)
		{
			int space = 0;
			const auto cargo = Hk::Player::EnumCargo(client, space);
			const auto isLoose = [](const CargoInfo& item) {
				return !item.isMounted;
			};
			if (cargo.has_error() || std::ranges::none_of(cargo.value(), isLoose))
				return;
			Note(player.name + L" drops something");
			GetServer().JettisonCargo(client, {ship, std::ranges::find_if(cargo.value(), isLoose)->id, 1});
		}
	}

	/**
	 * @brief Lets somebody on a base do something.
	 * @param player The player.
	 */
	void ActOnBase(const Player& player)
	{
		static const std::vector<std::string> goods {"commodity_gold", "commodity_food", "commodity_diamonds", "power"};
		const auto& good = ChooseFrom(goods);
		const int action = Choose(0, 9);
		if (action < 5)
		{
			const auto system = Hk::Client::GetPlayerSystem(player.client).value_or(L"nowhere");
			Note(
			    std::format(L"{} undocks from {} in {}", player.name, Hk::Client::GetBaseNickByID(Players[player.client].baseId).value_or(L"nowhere"), system));
			player.Launch();
		}
		else if (action < 7 && GetCash(player) > 100'000)
		{
			Note(player.name + L" buys " + ToWide(good));
			(void)player.Buy(good, Choose(1, 3));
		}
		else if (action < 8 && Hk::Player::CountCargo(player.client, CreateID(good.c_str())) > 1)
		{
			Note(player.name + L" sells " + ToWide(good));
			(void)player.Sell(good, 1);
		}
		else if (action == 9)
		{
			Note(player.name + L" looks at the mission board");
			constexpr ushort OFFER = 0x200 | FLPacket::FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER;
			constexpr ulong MISSION_BOARD = 2;
			hookClient->Send_FLPACKET_SERVER_GFCOMPLETEMISSIONCOMPUTERLIST(player.client, Players[player.client].baseId);
			const auto packets = FakeNetwork::TakePackets(player.client);
			if (std::ranges::any_of(packets, [](const auto& packet) { return *reinterpret_cast<const ushort*>(packet.data()) == OFFER; }))
				GetServer().MissionResponse(1, MISSION_BOARD, Choose(0, 3) > 0, player.client);
		}
	}

	/**
	 * @brief Lets somebody join or leave a group, or leave the game.
	 * @param player The player.
	 */
	void ActAnywhere(const Player& player)
	{
		const uint group = Players.GetGroupID(player.client);
		const auto& other = *ChooseFrom(players_);
		switch (Choose(0, 5))
		{
			case 0:
			case 1:
				if (group || other.client == player.client)
					break;
				Note(player.name + L" joins " + other.name);
				Write(other, L"/invite " + player.name);
				if (auto* newGroup = CPlayerGroup::FromGroupID(Players.GetGroupID(other.client)))
					newGroup->AddMember(player.client);
				break;
			case 2:
				if (!group)
					break;
				Note(player.name + L" leaves the group");
				CPlayerGroup::FromGroupID(group)->DelMember(player.client);
				break;
			case 3:
				Note(player.name + L" selects the character again");
				SelectAgain(player);
				break;
			case 4:
				Note(player.name + L" clicks a button");
				GetServer().PopUpDialog(player.client, Choose(0, 1) ? LEFT_YES : CENTER_NO);
				break;
			default:
				Note(player.name + L" leaves");
				inTunnel_.erase(player.client);
				std::erase_if(players_, [&player](const auto& one) { return one.get() == &player; });
				break;
		}
	}

	/**
	 * @brief Lets somebody go to the list of characters, and come back.
	 * @param player The player.
	 */
	static void SelectAgain(const Player& player)
	{
		player.GoToCharacterList();
		Wait(1);              // the server takes the ship out of space
		if (IsOnline(player)) // it can also have disconnected them, for example because it takes them for a cheater
			player.Select(player.name);
	}

	/** @brief Lets somebody come to the server. */
	void Join()
	{
		const std::wstring name = (Choose(0, 3) ? L"P" : L"[LN]P") + std::to_wstring(++names_);
		Note(name + L" comes");
		players_.push_back(std::make_unique<Player>(name));
		(void)RunAsAdmin(L"setcash " + name + L" 5000000");
	}

	/**
	 * @brief Reads a part of a packet.
	 * @param packet The packet.
	 * @param start Where the part starts.
	 * @return The part. It is empty if the packet is shorter.
	 */
	template<typename T>
	static T Get(const FakeNetwork::Packet& packet, size_t start)
	{
		T value {};
		if (packet.size() >= start + sizeof(value))
			memcpy(&value, packet.data() + start, sizeof(value));
		return value;
	}

	/**
	 * @brief Does what the game of a player does when it gets something from the server.
	 * @param player The player.
	 */
	void Answer(const Player& player)
	{
		constexpr ushort FROM_SERVER = 0x200;
		const uint client = player.client;
		for (const auto& packet : FakeNetwork::TakePackets(client))
		{
			const auto type = Get<ushort>(packet, 0);
			if (type == (FROM_SERVER | FLPacket::FLPACKET_SERVER_REQUESTCREATESHIPRESP))
			{
				constexpr size_t AFTER_ANSWER = sizeof(ushort) + sizeof(bool);
				ships_[client] = Get<uint>(packet, AFTER_ANSWER);
				continue;
			}

			// The others in the system get these as well
			const auto ship = Get<uint>(packet, sizeof(ushort));
			if (!ship || ship != ships_[client])
				continue;

			if (type == (FROM_SERVER | FLPacket::FLPACKET_SERVER_SYSTEM_SWITCH_OUT))
			{
				Note(player.name + L" is in the tunnel");
				inTunnel_.insert(client);
				GetServer().SystemSwitchOutComplete(ship, client);
			}
			else if (type == (FROM_SERVER | FLPacket::FLPACKET_SERVER_SYSTEM_SWITCH_IN))
			{
				Note(player.name + L" is in the next system");
				inTunnel_.erase(client);
				GetServer().JumpInComplete(Players[client].systemId, ship);
			}
			else if (type == (FROM_SERVER | FLPacket::FLPACKET_SERVER_LAND))
			{
				Note(player.name + L" arrives at a base");
				ships_.erase(client);
				GetServer().BaseEnter(Get<FLPACKET_LAND>(packet, sizeof(ushort)).iTargetBase, client);
			}
		}

		// The game sends where the ship is several times each second. Without that, the server lets it fly on faster and faster.
		if (Players[client].shipId && !inTunnel_.contains(client) && FindShip(Players[client].shipId))
			player.SendPosition();
	}

	/** @brief Finds errors on the console of FLHook. */
	void CheckConsole()
	{
		for (const auto& line : TakeConsole())
		{
			consoleSize_ += line.size() + 1;
			// The characters of those who have left are deleted, also if they still wait for a new name or another account
			if (line.find("ERR") == std::string::npos || line.ends_with("failed (There is no character with this name.)"))
				continue;
			const auto text = line.substr(std::min(line.find(") "), line.size()));
			history << text << '\n';
			if (errors_[text]++ == 0)
				FAIL_CHECK("step ", steps_, ": ", line);
		}
	}

	/**
	 * @brief Finds out whether something has left numbers in the registers for calculations. If that happens too often, all later results are wrong.
	 * @param what What has happened before.
	 */
	void CheckRegisters(const char* what)
	{
		constexpr ushort ALL_FREE = 0xFFFF;
		std::array<ushort, 14> state {};
		auto* data = state.data();
		__asm {
			mov eax, data
			fnstenv [eax]
			fldenv [eax]
			emms
		}
		if (state[4] == ALL_FREE) return;
		const auto text = std::format("{} has left numbers in the registers ({:#x})", what, state[4]);
		history << text << '\n';
		if (errors_[text]++ == 0)
			FAIL_CHECK("step ", steps_, ": ", text);
	}

	/** @brief Finds things at places that can't be right. The physics of the game does not survive that. */
	void CheckPlaces()
	{
		constexpr float LIMIT = 1e7f;
		for (const auto kind : {CObject::CSHIP_OBJECT, CObject::CSOLAR_OBJECT, CObject::CLOOT_OBJECT})
		{
			for (auto* object = CObject::FindFirst(kind); object; object = CObject::FindNext())
			{
				const Vector position = object->get_position();
				const Vector speed = object->get_velocity();
				if (Hk::Math::Distance3D(position, {}) < LIMIT && Hk::Math::Distance3D(speed, {}) < LIMIT)
					continue;
				const uint id = static_cast<const CSimple*>(object)->get_id();
				const auto text = std::format("{} of {} is at {} {} {} and has the speed {} {} {}",
				    id,
				    ToNarrow(ToWCharSafe(Players.GetActiveCharacterName(Hk::Client::GetClientIdByShip(id).value_or(0)))),
				    position.x,
				    position.y,
				    position.z,
				    speed.x,
				    speed.y,
				    speed.z);
				history << text << '\n';
				if (errors_["place"]++ == 0)
					FAIL_CHECK("step ", steps_, ": ", text);
			}
		}
	}

	/** @brief Finds players whose base is in another system than they are. That happens if the server has loaded an old state of their character. */
	void CheckSystems()
	{
		for (const auto& player : players_)
		{
			const auto& data = Players[player->client];
			const auto* base = data.baseId ? Universe::get_base(data.baseId) : nullptr;
			if (!base || base->systemId == data.systemId)
				continue;
			const auto text = std::format("{} is on {}, but in the system {}", ToNarrow(player->name), data.baseId, data.systemId);
			history << text << '\n';
			if (errors_["system"]++ == 0)
				FAIL_CHECK("step ", steps_, ": ", text);
		}
	}

	/** @brief Lets a random player do something. */
	void Act()
	{
		if (players_.empty() || (players_.size() < MOST_PLAYERS && Choose(0, 9) == 0))
		{
			Join();
			return;
		}
		const auto& player = *ChooseFrom(players_);
		if (ClientInfo[player.client].isDisconnected || inTunnel_.contains(player.client))
			return;
		const auto& data = Players[player.client];
		const int action = Choose(0, 19);
		if (action == 0)
			RunAdminCommand();
		else if (action < 3)
			ActAnywhere(player);
		else if (action < 5)
			Write(player, CreateText());
		else if (action < 10)
			Write(player, CreateCommand(GetPlayerCommands()));
		else if (data.shipId)
			ActInSpace(player);
		else if (data.baseId)
			ActOnBase(player);
		else
		{
			Note(player.name + L" comes back after the ship was destroyed");
			SelectAgain(player);
		}
	}

  public:
	/**
	 * @brief Prepares the players.
	 * @param seed With the same number, they do the same things again.
	 */
	explicit Crowd(uint seed) : random_(seed) {}

	/**
	 * @brief Lets the players do things.
	 * @param steps How many.
	 */
	void Play(int steps)
	{
		history = std::ofstream("stress.log");
		history << std::unitbuf; // everything is on the disk at once
		for (int i = 0; i < steps; i++)
		{
			steps_++;
			Act();
			CheckRegisters("what the player did");
			if (Choose(0, 2) == 0)
				Wait(Choose(1, 3));
			CheckRegisters("the time after it");
			std::erase_if(players_, [this](const auto& player) {
				if (IsOnline(*player))
					return false;
				Note(player->name + L" is gone");
				inTunnel_.erase(player->client);
				ships_.erase(player->client);
				return true;
			});
			for (const auto& player : players_)
				Answer(*player);
			CheckRegisters("the answer to the server");
			CheckConsole();
			CheckPlaces();
			CheckSystems();
		}
	}

	/** @brief Lets everyone leave, and removes what they have left in space. */
	void EndPlay()
	{
		Note(L"everyone leaves");
		players_.clear();
		inTunnel_.clear();
		ships_.clear();
		for (const auto* command : {L"aidestroy", L"solardestroy", L"storystop", L"missionstop rescue", L"missionstop bounty", L"missionstop escort"})
			(void)RunAsAdmin(command);
		Wait(600);
		CheckConsole();
		history.close();
		if (errors_.size() == knownErrors_)
			return;
		knownErrors_ = errors_.size();
		std::filesystem::rename("stress.log", std::format("stress to step {}.log", steps_));
	}

	/**
	 * @brief Finds how much memory is in use, without what the tests need for the console.
	 * @return The size in KB.
	 */
	size_t GetMemory() const
	{
		PROCESS_MEMORY_COUNTERS_EX memory {};
		GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory));
		return (memory.PrivateUsage - consoleSize_) / 1024;
	}

	/**
	 * @brief Finds how many things the players have done.
	 * @return The number.
	 */
	int GetSteps() const { return steps_; }
};

/**
 * @brief Finds a number that was given to the test.
 * @param variable The environment variable.
 * @param standard The number if there is none.
 * @return The number.
 */
static int GetNumber(const char* variable, int standard)
{
	std::array<char, 20> text {};
	GetEnvironmentVariableA(variable, text.data(), text.size());
	return text[0] ? std::strtol(text.data(), nullptr, 10) : standard;
}

TEST_CASE("Stress: the server runs for a long time" * doctest::skip())
{
	std::vector<std::unique_ptr<LoadedPlugin>> plugins;
	for (const auto& file : std::filesystem::directory_iterator("plugins"))
	{
		const auto name = file.path().stem().string();
		const auto settings = SETTINGS.find(name);
		if (file.path().extension() == ".dll" && name != "missions")
			plugins.push_back(std::make_unique<LoadedPlugin>(name, settings != SETTINGS.end() ? settings->second : ""));
	}
	std::filesystem::copy(std::filesystem::path(DOCS_FOLDER) / "examples" / "missions", "config/missions");
	plugins.push_back(std::make_unique<LoadedPlugin>("missions"));
	for (const auto& line : TakeConsole())
		CHECK_MESSAGE(line.find("ERR") == std::string::npos, line);

	AddVectoredExceptionHandler(1, NoteException);
	Crowd crowd(GetNumber("STRESS_SEED", 1));
	const auto start = Hk::Time::GetUnixSeconds();
	const auto end = std::chrono::steady_clock::now() + std::chrono::minutes(GetNumber("STRESS_MINUTES", 10));
	while (std::chrono::steady_clock::now() < end)
	{
		constexpr int STEPS = 2000;
		crowd.Play(STEPS);
		crowd.EndPlay();
		std::cout << std::format("{} steps, {:.1f} hours on the server, {} KB, {} ships, {} solars",
		                 crowd.GetSteps(),
		                 static_cast<float>(Hk::Time::GetUnixSeconds() - start) / 3600,
		                 crowd.GetMemory(),
		                 CountObjects(CObject::CSHIP_OBJECT),
		                 CountObjects(CObject::CSOLAR_OBJECT))
		          << '\n'
		          << std::flush;
	}
}
