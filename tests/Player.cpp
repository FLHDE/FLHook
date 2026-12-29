#include "Test.hpp"

/** @brief Finds the server. */
IServerImpl& GetServer()
{
	static IServerImpl* volatile server = &Server;
	return *server;
}

/**
 * @brief Connects somebody to the server, and logs them in.
 * @param account The ID of the account. It is created if it does not exist.
 * @return Their client ID.
 */
static uint Login(const std::wstring& account)
{
	const ClientId client = FakeNetwork::Connect();
	SLoginInfo login {};
	wcscpy_s(login.wszAccount, account.c_str());
	login.bCreateAccount = true;
	GetServer().Login(login, client);
	GetServer().CharacterInfoReq(client, false); // the game asks for the list of characters
	return client;
}

/**
 * @brief Creates an ID for an account.
 * @return The ID.
 */
static std::wstring GetNewAccount()
{
	static uint accounts = 0;
	return std::format(L"00000000-00000000-00000000-{:08x}", ++accounts);
}

/** @brief Connects a new player to the server, and selects their character. */
Player::Player(const std::wstring& name) : name(name), account(GetNewAccount())
{
	client = Login(account);
	CreateCharacter(name);
	Select(name);
	(void)Read(); // the welcome message
}

Player::~Player()
{
	Leave();
	st6::wstring id(ToUShort(account.c_str()));
	Players.DeleteAccount(id); // with all characters
}

/** @brief Plays with a character. */
void Player::Select(const std::wstring& character) const
{
	CHARACTER_ID file {};
	strcpy_s(file.szCharFilename, (ToNarrow(Hk::Client::GetCharFileName(character).value()) + ".fl").c_str());
	GetServer().CharacterSelect(file, client);
	if (const uint base = Players[client].baseId)
		GetServer().BaseEnter(base, client);
}

/** @brief Adds another character to the account. */
void Player::CreateCharacter(const std::wstring& character) const
{
	SCreateCharacterInfo info {};
	wcscpy_s(info.wszCharname, character.c_str());
	info.iNickName = CreateID("new_player");
	info.iBase = CreateID("li01_01_base");
	info.iPackage = CreateID("ge_fighter");
	info.iPilot = CreateID("pilot");
	GetServer().CreateNewCharacter(info, client);
}

/** @brief Leaves the game to select another character. */
void Player::GoToCharacterList() const
{
	GetServer().CharacterInfoReq(client, false);
}

/** @brief Buys goods on the base. */
Lines Player::Buy(const std::string& good, int count) const
{
	(void)Read();
	SGFGoodBuyInfo purchase {};
	purchase.baseId = Players[client].baseId;
	purchase.iGoodId = CreateID(good.c_str());
	purchase.iCount = count;
	GetServer().GFGoodBuy(purchase, client);
	return Read();
}

/** @brief Sells goods on the base. */
Lines Player::Sell(const std::string& good, int count) const
{
	(void)Read();
	GetServer().GFGoodSell({0, CreateID(good.c_str()), count}, client);
	return Read();
}

/** @brief Undocks. */
void Player::Launch() const
{
	const auto& data = Players[client];
	const uint base = data.baseId;
	GetServer().RequestCreateShip(client);
	if (base) // the server disconnects those who leave a base on which they are not
		GetServer().BaseExit(base, client);
	GetServer().PlayerLaunch(data.iCreatedShipId, client);
	GetServer().LaunchComplete(base, data.shipId);
}

/** @brief Arrives at a base to which the server has moved the player. */
void Player::Land(const std::string& base) const
{
	Wait(1); // the server takes the ship out of space
	GetServer().BaseEnter(CreateID(base.c_str()), client);
}

/** @brief Tells the server where the ship is. */
void Player::SendPosition() const
{
	const auto [position, rotation] = Hk::Solar::GetLocation(GetShip(*this), IdType::Ship).value();
	SendPosition(position, rotation);
}

/** @brief Flies to another place. */
void Player::SendPosition(const Vector& position, const Matrix& rotation) const
{
	SSPObjUpdateInfo info {};
	info.ship = GetShip(*this);
	info.vPos = position;
	info.vDir = Hk::Math::MatrixToQuaternion(rotation);
	info.dTimestamp = Timing::GetGlobalTime();
	GetServer().SPObjUpdate(info, client);
}

/** @brief Selects the ship of another player. */
void Player::Target(const Player& other) const
{
	Target(GetShip(other));
}

/** @brief Selects something in space. */
void Player::Target(uint object) const
{
	const uint ship = Players[client].shipId;
	GetServer().SetTarget(client, {ship, 0, object, 0});
}

/** @brief Asks for permission to dock at an object in space. */
Lines Player::AskToDock(const std::string& object) const
{
	(void)Read();
	GetServer().RequestEvent(0, Players[client].shipId, CreateID(object.c_str()), 0, 0, client);
	return Read();
}

/** @brief Does not want to dock after all. */
Lines Player::CancelDocking() const
{
	(void)Read();
	GetServer().RequestCancel(0, Players[client].shipId, 0, 0, client);
	return Read();
}

/**
 * @brief Destroys a ship as the server does it. FLHook finds the damage behind the two arguments of the function.
 * @param object The ship.
 * @param killerShip The ship of the killer.
 * @param damage The damage.
 */
static void DestroyShip(IObjInspectImpl* object, uint killerShip, const DamageList* damage)
{
	constexpr auto DESTROYED = static_cast<uint>(DestroyType::FUSE);
	const char* table = *reinterpret_cast<const char* const*>(object);
	const auto function = *reinterpret_cast<const DWORD*>(table + (SRV_ADDR(0x87274) - table));
	__asm {
		push damage
		push killerShip
		push DESTROYED
		mov ecx, object
		call function
		add esp, 4
	}
}

/** @brief Hits the hull of a ship. */
DamageList Player::Shoot(uint ship, float damage) const
{
	constexpr DWORD HULL_WAS_HIT = 0x872CC;
	auto* object = GetInspect(ship);
	DamageList list;
	list.set_inflictor_owner_player(client);
	list.set_inflictor_id(GetShip(*this));
	list.set_cause(DamageCause::Gun);
	CallInTable(HULL_WAS_HIT, object, damage, &list);

	constexpr ushort HULL = 1;
	if (!list.damageEntries.empty() && list.get_hit_pts_left(HULL) == 0)
		DestroyShip(object, GetShip(*this), &list);
	return list;
}

/** @brief Destroys the ship of a player, without anyone who has shot at it. */
void DestroyShip(const Player& player, DamageCause cause)
{
	DamageList damage;
	damage.set_cause(cause);
	DestroyShip(GetInspect(GetShip(player)), 0, &damage);
}

/** @brief Joins the group of another player. */
void Player::JoinGroup(const Player& other) const
{
	other.Say(L"/invite " + name);
	auto* group = CPlayerGroup::FromGroupID(Players.GetGroupID(other.client));
	REQUIRE(group);
	REQUIRE(group->AddMember(client));
}

/** @brief Leaves the server. */
void Player::Leave() const
{
	FakeNetwork::Disconnect(client);
}

/** @brief Connects to the server again, after they have left or were kicked. */
void Player::ComeBack()
{
	client = Login(account);
}

/** @brief Writes in the chat. */
Lines Player::Say(const std::wstring& text, uint to) const
{
	std::array<char, 0x1000> data {};
	uint size = 0;
	(void)Hk::Message::FMsgEncodeXML(L"<TEXT>" + XMLText(text) + L"</TEXT>", data.data(), data.size(), size);

	(void)Read();
	IServerImplHook::SubmitChat({client}, size, data.data(), {to}, -1);
	Lines answer = Read();
	std::erase(answer, text); // FLHook also shows players the command that they have typed
	return answer;
}

/** @brief Finds what was in the chat since the last time. */
Lines Player::Read() const
{
	constexpr ushort CHAT = 0x105;
	constexpr ushort WAS_MOVED = 0x207;
#pragma pack(push, 1)

	/** @brief A message for the chat, as the server sends it. */
	struct ChatPacket
	{
		ushort type;
		uint size;
		char text[1];
	};
#pragma pack(pop)

	IServerImplHook::Update();
	Lines lines;
	for (const auto& packet : FakeNetwork::TakePackets(client))
	{
		const auto* chat = reinterpret_cast<const ChatPacket*>(packet.data());
		const bool isEvent = *reinterpret_cast<const uint*>(packet.data() + packet.size() - sizeof(uint)) == SpecialChatIds::GROUP_EVENT;
		if (chat->type == CHAT && !isEvent)
			lines.push_back(Hk::Message::ReadChatText(chat->text, chat->size));

		// The ship is where the game says. If the server moves it, the game has to answer.
		if (Vector place {}; chat->type == WAS_MOVED && GetShip(*this))
		{
			memcpy(&place, packet.data() + 14, sizeof(place));
			for (int i = 0; i < 2; i++) // after one answer, the server thinks that the ship flies on at the speed it came with
			{
				SendPosition(place, EulerMatrix({0, 0, 0}));
				Wait(1);
			}
		}
	}
	return lines;
}

/** @brief Checks whether a player is on the server. */
bool IsOnline(const Player& player)
{
	return Hk::Client::IsValidClientID(player.client);
}

/** @brief Finds the ship of a player. */
uint GetShip(const Player& player)
{
	return Players[player.client].shipId;
}

/** @brief Finds the credits of a player. */
uint GetCash(const Player& player)
{
	return Hk::Player::GetCash(player.client).value();
}

/** @brief Finds how much of the hull of a ship is left. */
float GetHull(uint ship)
{
	float hull = 0;
	float maximum = 0;
	pub::SpaceObj::GetHealth(ship, hull, maximum);
	return hull;
}

/** @brief Creates a ship of a faction in New York. */
uint CreateNpc(const std::string& faction, const std::string& ship, const std::string& loadout)
{
	pub::SpaceObj::ShipInfo info {};
	info.iFlag = 1;
	info.iSystem = CreateID("li01");
	info.shipArchetype = CreateID(ship.c_str());
	info.iLoadout = CreateID(loadout.c_str());
	info.mOrientation = EulerMatrix({0, 0, 0});
	info.iHealth = UINT_MAX;

	FmtStr name(0, nullptr);
	name.begin_mad_lib(0);
	name.end_mad_lib();
	pub::Reputation::Alloc(info.iRep, name, name);
	uint group = 0;
	pub::Reputation::GetReputationGroup(group, faction.c_str());
	pub::Reputation::SetAffiliation(info.iRep, group);

	uint id = 0;
	pub::SpaceObj::Create(id, info);
	return id;
}

/** @brief Finds the object that the server has for a ship. */
IObjInspectImpl* GetInspect(uint ship)
{
	IObjInspectImpl* object = nullptr;
	uint unknown = 0;
	REQUIRE(GetShipInspect(ship, object, unknown));
	return object;
}

NewLoot::NewLoot()
{
	for (const auto* object = CObject::FindFirst(CObject::CLOOT_OBJECT); object; object = CObject::FindNext())
		old_.insert(static_cast<const CSimple*>(object)->get_id());
}

/** @brief Counts the items. */
std::map<uint, uint> NewLoot::Count() const
{
	std::map<uint, uint> count;
	for (auto* object = CObject::FindFirst(CObject::CLOOT_OBJECT); object; object = CObject::FindNext())
	{
		const auto* loot = reinterpret_cast<const CLoot*>(object);
		if (!old_.contains(static_cast<const CSimple*>(object)->get_id()))
			count[loot->contents_arch()->iArchId] += loot->get_units();
	}
	return count;
}

/**
 * @brief Finds all ships and solars.
 * @return Their IDs.
 */
static std::set<uint> FindShipsAndSolars()
{
	std::set<uint> ids;
	for (const auto kind : {CObject::CSHIP_OBJECT, CObject::CSOLAR_OBJECT})
	{
		for (const auto* object = CObject::FindFirst(kind); object; object = CObject::FindNext())
		{
			if (const uint id = static_cast<const CSimple*>(object)->get_id(); pub::SpaceObj::ExistsAndAlive(id) == 0)
				ids.insert(id);
		}
	}
	return ids;
}

NewObjects::NewObjects() : old_(FindShipsAndSolars())
{
}

/** @brief Finds the new ones that still exist. */
std::vector<uint> NewObjects::Get() const
{
	std::vector<uint> ids;
	std::ranges::set_difference(FindShipsAndSolars(), old_, std::back_inserter(ids));
	return ids;
}

/** @brief Counts what the server has sent to a player about some things since the last time. */
int CountPackets(const Player& player, const std::vector<std::string>& nicknames)
{
	return static_cast<int>(std::ranges::count_if(FakeNetwork::TakePackets(player.client), [&nicknames](const auto& packet) {
		return std::ranges::all_of(nicknames, [&packet](const auto& nickname) {
			const uint id = CreateID(nickname.c_str());
			return !std::ranges::search(packet, std::as_bytes(std::span(&id, 1))).empty();
		});
	}));
}

/** @brief Counts the ships or the solars in all systems. */
int CountObjects(CObject::Class kind)
{
	// A destroyed object remains for a while, and a new one can already have its ID
	std::set<uint> ids;
	for (const auto* object = CObject::FindFirst(kind); object; object = CObject::FindNext())
	{
		const uint id = static_cast<const CSimple*>(object)->get_id();
		if (pub::SpaceObj::ExistsAndAlive(id) == 0)
			ids.insert(id);
	}
	return static_cast<int>(ids.size());
}
