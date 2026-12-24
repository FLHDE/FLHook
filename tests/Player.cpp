#include "Test.hpp"

//! The hooks of FLHook are in the table of virtual functions, so the call has to go through it.
static IServerImpl& GetServer()
{
	static IServerImpl* volatile server = &Server;
	return *server;
}

static ClientId Login(const std::wstring& account)
{
	const ClientId client = FakeNetwork::Connect();
	SLoginInfo login {};
	wcscpy_s(login.wszAccount, account.c_str());
	login.bCreateAccount = true;
	GetServer().Login(login, client);
	return client;
}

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

void Player::Launch() const
{
	const auto& data = Players[client];
	const uint base = data.baseId;
	GetServer().RequestCreateShip(client);
	GetServer().BaseExit(base, client);
	GetServer().PlayerLaunch(data.iCreatedShipId, client);
	GetServer().LaunchComplete(base, data.shipId);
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
