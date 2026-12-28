// Players can be friends or enemies of each other, which the game shows with colors. After the IFF of Freelancer: Sirius Revival by Skotty.

#include "FriendOrFoe.hpp"

IMPORT uint damagedClientId;

namespace Plugins::FriendOrFoe
{
	const auto global = std::make_unique<Global>();

	/** @brief Where the number of a character is stored. It stays the same if they are renamed, and is gone when they are deleted. */
	constexpr auto OWN_NUMBER = L"friendorfoe.id";

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Finds the name of a player.
	 * @param client The player.
	 * @return The name.
	 */
	static std::wstring GetName(ClientId client)
	{
		return Hk::Client::GetCharacterNameByID(client).value_or(L"");
	}

	/**
	 * @brief Finds out where a player stores how they see another one.
	 * @param other The other player.
	 * @return The name of the value in the file of the character.
	 */
	static std::wstring GetPlaceFor(ClientId other)
	{
		return std::format(L"friendorfoe.{}", Hk::Ini::GetCharacterIniInt(other, OWN_NUMBER));
	}

	/**
	 * @brief Finds out how a player sees another one.
	 * @param client The player.
	 * @param other The other player.
	 * @return What the player has chosen.
	 */
	static Attitude GetAttitude(ClientId client, ClientId other)
	{
		return static_cast<Attitude>(Hk::Ini::GetCharacterIniInt(client, GetPlaceFor(other)));
	}

	/**
	 * @brief Finds out what two players are to each other. One is enough to be enemies, but both have to agree to be friends.
	 * @param client One of the players.
	 * @param other The other one.
	 * @return What they are to each other.
	 */
	static Attitude GetSharedAttitude(ClientId client, ClientId other)
	{
		return std::min(GetAttitude(client, other), GetAttitude(other, client));
	}

	/**
	 * @brief Lets the game show two players what they are to each other.
	 * @param client One of the players.
	 * @param other The other one.
	 */
	static void ShowAttitude(ClientId client, ClientId other)
	{
		int reputation = 0;
		int otherReputation = 0;
		pub::Player::GetRep(client, reputation);
		pub::Player::GetRep(other, otherReputation);
		const auto attitude = static_cast<float>(GetSharedAttitude(client, other));
		pub::Reputation::SetAttitude(reputation, otherReputation, attitude);
		pub::Reputation::SetAttitude(otherReputation, reputation, attitude);
	}

	/**
	 * @brief Changes how a player sees another one, and remembers it.
	 * @param client The player.
	 * @param other The other player.
	 * @param attitude What the player has chosen.
	 */
	static void SetAttitude(ClientId client, ClientId other, Attitude attitude)
	{
		if (!Hk::Ini::GetCharacterIniInt(other, OWN_NUMBER))
			Hk::Ini::SetCharacterIni(other, OWN_NUMBER, std::to_wstring(Hk::Math::RandomInt(1, INT_MAX)));

		const bool isNeutral = attitude == Attitude::Neutral;
		Hk::Ini::SetCharacterIni(client, GetPlaceFor(other), isNeutral ? L"" : std::to_wstring(static_cast<int>(attitude)));
		ShowAttitude(client, other);
	}

	/**
	 * @brief Finds the word for an attitude.
	 * @param attitude The attitude.
	 * @return The word.
	 */
	static std::wstring GetWord(Attitude attitude)
	{
		if (attitude == Attitude::Neutral)
			return L"neutral";
		return attitude == Attitude::Hostile ? L"hostile" : L"friendly";
	}

	/**
	 * @brief Finds the player that a command is about, and tells the player if there is none.
	 * @param client Who has typed the command.
	 * @param player The player that they have named. Without one, it is the player that they have targeted.
	 * @return The player, or 0 if there is none.
	 */
	static ClientId FindOther(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		const ClientId other = player ? player->client : Hk::Player::GetTargetClientID(client).value_or(0);
		if (other && other != client)
			return other;

		PrintUserCmdText(client, L"Target another player, or type a name.");
		return 0;
	}

	/**
	 * @brief Does what the commands /hostile, /neutral and /friend have in common.
	 * @param client Who has typed the command.
	 * @param player The player that they have named, if there is one.
	 * @param attitude What they have chosen.
	 */
	static void ChooseAttitude(ClientId client, const std::optional<OnlinePlayer>& player, Attitude attitude)
	{
		const ClientId other = FindOther(client, player);
		if (!other)
			return;

		const auto name = GetName(client);
		const auto otherName = GetName(other);
		const Attitude answer = GetAttitude(other, client);
		if (GetAttitude(client, other) == attitude)
		{
			const bool isWaiting = attitude == Attitude::Friendly && answer != Attitude::Friendly;
			PrintUserCmdText(client,
			    isWaiting ? std::format(L"You have already asked {} to be your friend.", otherName)
			              : std::format(L"You are already {} to {}.", GetWord(attitude), otherName));
			return;
		}

		SetAttitude(client, other, attitude);
		if (attitude != Attitude::Friendly)
		{
			const auto* addition = attitude == Attitude::Neutral && answer == Attitude::Hostile ? L" They are still hostile to you." : L"";
			PrintUserCmdText(client, std::format(L"You are {} to {} now.{}", GetWord(attitude), otherName, addition));
			PrintUserCmdText(other, std::format(L"{} is {} to you now.", name, GetWord(attitude)));
		}
		else if (answer == Attitude::Friendly)
		{
			PrintUserCmdText(client, std::format(L"You and {} are friends now.", otherName));
			PrintUserCmdText(other, std::format(L"You and {} are friends now.", name));
		}
		else
		{
			PrintUserCmdText(client, std::format(L"You have asked {} to be your friend.", otherName));
			PrintUserCmdText(other, std::format(L"{0} wants to be your friend. Type /friend {0} to accept.", name));
		}
	}

	/**
	 * @brief The command /hostile.
	 * @param client Who has typed it.
	 * @param player The player that they have named, if there is one.
	 */
	void UserCmdHostile(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ChooseAttitude(client, player, Attitude::Hostile);
	}

	/**
	 * @brief The command /neutral.
	 * @param client Who has typed it.
	 * @param player The player that they have named, if there is one.
	 */
	void UserCmdNeutral(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ChooseAttitude(client, player, Attitude::Neutral);
	}

	/**
	 * @brief The command /friend.
	 * @param client Who has typed it.
	 * @param player The player that they have named, if there is one.
	 */
	void UserCmdFriend(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ChooseAttitude(client, player, Attitude::Friendly);
	}

	/**
	 * @brief The command /attitude: tells what two players have chosen.
	 * @param client Who has typed it.
	 * @param player The player that they have named, if there is one.
	 */
	void UserCmdAttitude(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		if (const ClientId other = FindOther(client, player))
		{
			PrintUserCmdText(client,
			    std::format(
			        L"You are {} to {}. They are {} to you.", GetWord(GetAttitude(client, other)), GetName(other), GetWord(GetAttitude(other, client))));
		}
	}

	/**
	 * @brief Called after a player gets to know about a ship. The game doesn't remember what they are to each other.
	 * @param client The player.
	 * @param packet The ship.
	 */
	void AfterCreateShip(ClientId& client, FLPACKET_CREATESHIP& packet)
	{
		if (const auto other = Hk::Client::GetClientIdByShip(packet.iSpaceId); other.has_value() && other.value() != client)
			ShowAttitude(client, other.value());
	}

	/**
	 * @brief Makes a player hostile to somebody who has attacked them or their group, unless they are friends.
	 * @param client The player.
	 * @param attacker Who has attacked.
	 * @param victim What was attacked, for the message.
	 */
	static void BecomeHostile(ClientId client, ClientId attacker, const std::wstring& victim)
	{
		if (GetAttitude(client, attacker) == Attitude::Hostile || GetSharedAttitude(client, attacker) == Attitude::Friendly)
			return;

		SetAttitude(client, attacker, Attitude::Hostile);
		PrintUserCmdText(client, std::format(L"{} has attacked {}. You are hostile to them now.", GetName(attacker), victim));
		PrintUserCmdText(attacker, std::format(L"{} is hostile to you now.", GetName(client)));
	}

	/**
	 * @brief Called when something is damaged. Finds out whether a player has attacked another one.
	 * @param damageList The damage.
	 * @param subObjectId The part that was hit.
	 * @param newHitPoints What is left of it.
	 * @param fate Whether this part breaks off or explodes.
	 */
	void AfterAddDamageEntry(const DamageList** damageList, [[maybe_unused]] const ushort& subObjectId, [[maybe_unused]] const float& newHitPoints,
	    [[maybe_unused]] const enum DamageEntry::SubObjFate& fate)
	{
		const DamageList& damage = **damageList;
		const ClientId victim = damagedClientId;
		// Without an entry, the hit has no effect because players can't fight here
		if (!global->config.hostileWhenAttacked || !victim || damage.damageEntries.empty() || damage.get_cause() == DamageCause::Collision)
			return;

		const ClientId attacker = Hk::Client::GetClientIdByShip(damage.get_inflictor_id()).value_or(0);
		const auto group = Hk::Player::GetGroupMembers(victim).value_or(std::vector<GroupMember> {});
		if (!attacker || attacker == victim || std::ranges::find(group, attacker, &GroupMember::client) != group.end() ||
		    GetSharedAttitude(victim, attacker) == Attitude::Friendly)
			return;

		BecomeHostile(victim, attacker, L"you");
		for (const auto& member : group)
		{
			if (member.client != victim)
				BecomeHostile(member.client, attacker, L"your group");
		}
	}

	const std::vector commands = {
	    PlayerCommand(
	        L"/hostile", L"[player]", UserCmdHostile, L"You and a player see each other as enemies. Without a name, it is the player you have targeted."),
	    PlayerCommand(L"/neutral", L"[player]", UserCmdNeutral, L"Ends that you are hostile or friendly to a player."),
	    PlayerCommand(L"/friend", L"[player]", UserCmdFriend, L"Asks a player to be your friend, or accepts it if they have asked you."),
	    PlayerCommand(L"/attitude", L"[player]", UserCmdAttitude, L"Shows whether you and a player are hostile, neutral or friendly to each other."),
	};
} // namespace Plugins::FriendOrFoe

using namespace Plugins::FriendOrFoe;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	using enum HookedCall;
	using enum HookStep;

	info->SetName("Friend or Foe");
	info->SetShortName("friend_or_foe");
	info->SetDescription(
	    "Players can make others their friends or enemies, so that the game shows them in green or red. Whoever attacks a player becomes an enemy "
	    "of the whole group.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_CREATESHIP, &AfterCreateShip, After);
	info->AddHook(IEngine__AddDamageEntry, &AfterAddDamageEntry, After);
}
