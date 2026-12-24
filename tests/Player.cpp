#include "Test.hpp"

/**
 * @brief Finds the server. The hooks of FLHook are in the table of virtual functions, so the call has to go through it.
 * @return The server.
 */
static IServerImpl& GetServer()
{
	static IServerImpl* volatile server = &Server;
	return *server;
}

/**
 * @brief Connects somebody to the server, and logs them in.
 * @param account The ID of the account. It is created if it does not exist.
 * @return Their client ID.
 */
static ClientId Login(const std::wstring& account)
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
	st6::wstring character(ToUShort(name.c_str()));
	Players.DeleteCharacterFromName(character);
}

void Player::Select(const std::wstring& character) const
{
	CHARACTER_ID file {};
	strcpy_s(file.szCharFilename, (wstos(Hk::Client::GetCharFileName(character).value()) + ".fl").c_str());
	GetServer().CharacterSelect(file, client);
	if (const uint base = Players[client].baseId)
		GetServer().BaseEnter(base, client);
}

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

void Player::GoToCharacterList() const
{
	GetServer().CharacterInfoReq(client, false);
}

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

Lines Player::Sell(const std::string& good, int count) const
{
	(void)Read();
	GetServer().GFGoodSell({0, CreateID(good.c_str()), count}, client);
	return Read();
}

void Player::Launch() const
{
	const auto& data = Players[client];
	const uint base = data.baseId;
	GetServer().RequestCreateShip(client);
	GetServer().BaseExit(base, client);
	GetServer().PlayerLaunch(data.iCreatedShipId, client);
	GetServer().LaunchComplete(base, data.shipId);
}

void Player::SendPosition() const
{
	SSPObjUpdateInfo info {};
	const auto [position, rotation] = Hk::Solar::GetLocation(GetShip(*this), IdType::Ship).value();
	info.vPos = position;
	info.vDir = Hk::Math::MatrixToQuaternion(rotation);
	info.dTimestamp = 1;
	GetServer().SPObjUpdate(info, client);
}

void Player::Target(const Player& other) const
{
	const uint ship = Players[client].shipId;
	GetServer().SetTarget(client, {ship, 0, Players[other.client].shipId, 0});
}

Lines Player::AskToDock(const std::string& object) const
{
	(void)Read();
	GetServer().RequestEvent(0, Players[client].shipId, CreateID(object.c_str()), 0, 0, client);
	return Read();
}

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

void DestroyShip(const Player& player, DamageCause cause)
{
	DamageList damage;
	damage.set_cause(cause);
	DestroyShip(GetInspect(GetShip(player)), 0, &damage);
}

void Player::Leave() const
{
	FakeNetwork::Disconnect(client);
}

void Player::ComeBack()
{
	client = Login(account);
}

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

Lines Player::Read() const
{
	constexpr ushort CHAT = 0x105;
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
	}
	return lines;
}

uint GetShip(const Player& player)
{
	return Players[player.client].shipId;
}

uint GetCash(const Player& player)
{
	return Hk::Player::GetCash(player.client).value();
}

uint CreateNpc(const std::string& faction)
{
	pub::SpaceObj::ShipInfo info {};
	info.iFlag = 1;
	info.iSystem = CreateID("li01");
	info.shipArchetype = CreateID("ge_fighter");
	info.iLoadout = CreateID("MP_ge_fighter");
	info.mOrientation = EulerMatrix({0, 0, 0});
	info.iHealth = UINT_MAX;

	FmtStr name(0, nullptr);
	name.begin_mad_lib(0);
	name.end_mad_lib();
	pub::Reputation::Alloc(info.iRep, name, name);
	uint group = 0;
	pub::Reputation::GetReputationGroup(group, faction.c_str());
	pub::Reputation::SetAffiliation(info.iRep, group);

	uint ship = 0;
	pub::SpaceObj::Create(ship, info);
	return ship;
}

IObjInspectImpl* GetInspect(uint ship)
{
	IObjInspectImpl* object = nullptr;
	uint unknown = 0;
	REQUIRE(GetShipInspect(ship, object, unknown));
	return object;
}
