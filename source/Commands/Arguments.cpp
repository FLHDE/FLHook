#include "Commands/Commands.hpp"

#include <ranges>

/**
 * @brief Checks whether a word only has digits.
 * @param word The word.
 * @return True if that is the case.
 */
static bool IsNumber(const std::wstring& word)
{
	return !word.empty() && std::ranges::all_of(word, [](const wchar_t c) { return c >= L'0' && c <= L'9'; });
}

/**
 * @brief Removes the commas from e.g. "1,500,000".
 * @param word The number.
 * @return The number without commas, or nothing if they do not separate groups of three digits, because "1,5" can be meant as 1.5.
 */
static std::optional<std::wstring> RemoveThousandsSeparators(const std::wstring& word)
{
	const auto comma = word.find(L',');
	if (comma == std::wstring::npos)
		return word;

	if (comma == 0 || comma > 3)
		return std::nullopt;

	std::wstring result = word.substr(0, comma);
	for (size_t i = comma; i < word.size(); i += 4)
	{
		const auto group = word.substr(i + 1, 3);
		if (word[i] != L',' || group.size() != 3 || !IsNumber(group))
			return std::nullopt;
		result += group;
	}
	return result;
}

/** @brief Reads one word of the input, or rejects the input. */
void ReadArgument(CommandInput& input, size_t index, std::wstring& value)
{
	value = input.words[index];
}

/** @brief Reads the rest of the line. */
void ReadArgument(CommandInput& input, size_t index, Text& value)
{
	value = Text {input.words[index]};
}

/** @brief Reads what an admin may do. */
void ReadArgument(CommandInput& input, size_t index, Rights& value)
{
	const auto add = [](std::wstring& list, const wchar_t* separator, const std::wstring& name) {
		list += (list.empty() ? L"" : separator) + name;
	};

	const auto names = GetRightNames();
	auto text = ToLower(input.words[index]);
	std::ranges::replace(text, L',', L' ');
	std::wistringstream stream(text);
	for (std::wstring name; stream >> name;)
	{
		if (std::ranges::find(names, name) == names.end())
		{
			std::wstring all;
			for (const auto& right : names)
				add(all, L", ", right);
			input.Reject(std::format(L"'{}' is not one of these: {}.", name, all));
			return;
		}
		add(value, L",", name);
	}
	if (value.empty())
		input.Reject(L"Something is missing.");
}

/** @brief Reads a whole number. */
void ReadArgument(CommandInput& input, size_t index, uint& value)
{
	const auto& word = input.words[index];
	const auto number = wcstoull(word.c_str(), nullptr, 10);
	if (!IsNumber(word) || number > UINT_MAX)
		input.Reject(std::format(L"'{}' is not a number.", word));

	value = static_cast<uint>(number);
}

/** @brief Reads a whole number, which can be negative. */
void ReadArgument(CommandInput& input, size_t index, int& value)
{
	const auto& word = input.words[index];
	const auto number = wcstoll(word.c_str(), nullptr, 10);
	if (!IsNumber(word.starts_with(L'-') ? word.substr(1) : word) || number < INT_MIN || number > INT_MAX)
		input.Reject(std::format(L"'{}' is not a number.", word));

	value = static_cast<int>(number);
}

/** @brief Reads a number. */
void ReadArgument(CommandInput& input, size_t index, float& value)
{
	const auto& word = input.words[index];
	wchar_t* end = nullptr;
	value = wcstof(word.c_str(), &end);
	if (*end || !std::isfinite(value))
		input.Reject(std::format(L"'{}' is not a number.", word));
}

/** @brief Reads an amount of credits, e.g. 5000, 5,000, 5k or 1.5m. */
void ReadArgument(CommandInput& input, size_t index, Credits& value)
{
	const auto& word = input.words[index];
	const auto suffix = word.back();
	double factor = 1;
	if (suffix == L'k' || suffix == L'K')
		factor = 1'000;
	else if (suffix == L'm' || suffix == L'M')
		factor = 1'000'000;

	const auto digits = RemoveThousandsSeparators(factor > 1 ? word.substr(0, word.size() - 1) : word);
	if (digits && !digits->empty() && digits->front() != L'.' && digits->find_first_not_of(L"0123456789.") == std::wstring::npos)
	{
		wchar_t* end = nullptr;
		const double amount = wcstod(digits->c_str(), &end) * factor;

		// Nobody can have half a credit. The multiplication is not exact, though, so 1.1m is not exactly 1,100,000.
		if (const double rounded = std::round(amount); !*end && rounded <= UINT_MAX && std::abs(amount - rounded) < 0.001)
		{
			value.value = static_cast<uint>(rounded);
			return;
		}
	}

	input.Reject(std::format(L"'{}' is not an amount of credits.", word));
}

/** @brief Reads "on" or "off". */
void ReadArgument(CommandInput& input, size_t index, bool& value)
{
	const auto word = ToLower(input.words[index]);
	value = word == L"on";
	if (!value && word != L"off")
		input.Reject(std::format(L"'{}' is not on or off.", input.words[index]));
}

/**
 * @brief Finds the character of a player.
 * @param client The player.
 * @return The player, or nothing if there is no character in the game, e.g. because this client is in the character menu.
 */
static std::optional<OnlinePlayer> GetOnlinePlayer(uint client)
{
	const auto name = Hk::Client::GetCharacterNameByID(client);
	if (name.has_error() || Hk::Client::IsInCharSelectMenu(client))
		return std::nullopt;

	return OnlinePlayer {client, name.value()};
}

/** @brief The players who are online and fit a word. */
struct Matches
{
	std::optional<OnlinePlayer> withName;
	std::optional<OnlinePlayer> withId;
	std::vector<OnlinePlayer> withPart; // who have it somewhere in their name
};

/**
 * @brief Finds all players that a word can mean.
 * @param word What has been typed, in lower case.
 * @param search What the word can be: a name, an ID or any of them.
 * @return The players who have this name, this ID, or this as a part of their name.
 */
static Matches FindMatches(const std::wstring& word, PlayerSearch search)
{
	Matches matches;
	for (const ClientId client : Hk::Client::GetClients())
	{
		const auto player = GetOnlinePlayer(client);
		if (!player)
			continue;

		const auto name = ToLower(player->name);
		if (search != PlayerSearch::Id && name == word)
			matches.withName = player;
		if (search != PlayerSearch::Name && std::to_wstring(player->client) == word)
			matches.withId = player;
		if (search == PlayerSearch::Any && !IsNumber(word) && name.find(word) != std::wstring::npos)
			matches.withPart.push_back(*player);
	}
	return matches;
}

/**
 * @brief Finds the player for "me" and "target", which are never taken for a name. Otherwise somebody with such a name would get what is not meant for them.
 * @param input What has been typed, and by whom.
 * @param word One of the two words, in lower case.
 * @return The player, or nothing. The input is rejected if nobody is targeted.
 */
static std::optional<OnlinePlayer> ReadMeOrTarget(CommandInput& input, const std::wstring& word)
{
	const uint client = input.admin ? Hk::Client::GetClientIdFromCharName(input.admin->GetAdminName()).value_or(0) : input.client;
	if (word == L"me")
		return GetOnlinePlayer(client);

	const auto target = Hk::Player::GetTargetClientID(client);
	const auto player = target ? GetOnlinePlayer(target.value()) : std::nullopt;
	if (!player)
		input.Reject(L"You have not targeted a player.");
	return player;
}

/**
 * @brief Finds the player that a word means.
 * @param input What has been typed, and by whom.
 * @param typedWord The name, a part of it or the ID.
 * @return The player, or nothing if nobody who is online fits the word, or if it is not clear who is meant. Only then, the input is rejected.
 */
static std::optional<OnlinePlayer> FindOnlinePlayer(CommandInput& input, const std::wstring& typedWord)
{
	const auto word = ToLower(typedWord);
	const bool isInGame = !input.admin || input.admin->IsPlayer();
	if (isInGame && input.search == PlayerSearch::Any && (word == L"me" || word == L"target"))
		return ReadMeOrTarget(input, word);

	const auto [withName, withId, withPart] = FindMatches(word, input.search);
	const bool isName = input.search == PlayerSearch::Any && Hk::Client::GetAccountByCharName(typedWord);
	if (isName && withId && !(withName && withName->client == withId->client))
	{
		// Players can have a number as their name, so guessing could give somebody the credits that are meant for another
		input.Reject(std::format(L"{} is the name of one player and the ID of another. Type {} for the one with the ID{}.",
		    word,
		    withId->name,
		    withName ? std::format(L", or {} for the one with the name", withName->client) : L""));
		return std::nullopt;
	}

	if (withName || withId)
		return withName ? withName : withId;
	if (isName || withPart.empty()) // the player with this name is offline
		return std::nullopt;
	if (withPart.size() == 1 && input.canBeUndone)
		return withPart.front();

	std::wstring names;
	for (const auto& player : withPart | std::views::take(5))
		names += std::format(L"{}{} ({})", names.empty() ? L"" : L", ", player.name, player.client);
	if (withPart.size() == 1)
		input.Reject(std::format(L"{} is not online. Do you mean {}?", typedWord, names));
	else
		input.Reject(std::format(L"Several players have {} in their name: {}{}", typedWord, names, withPart.size() > 5 ? L", ..." : L"."));
	return std::nullopt;
}

/**
 * @brief Rejects the input because a player is not online.
 * @param input What has been typed, and by whom.
 * @param word The name or the ID that was typed.
 */
static void RejectAsOffline(CommandInput& input, const std::wstring& word)
{
	input.Reject(IsNumber(word) ? std::format(L"There is no player with the ID {}.", word) : std::format(L"{} is not online.", word));
}

/** @brief Finds a player who is online. */
void ReadArgument(CommandInput& input, size_t index, OnlinePlayer& value)
{
	const auto& word = input.words[index];
	if (const auto player = FindOnlinePlayer(input, word))
		value = *player;
	else
		RejectAsOffline(input, word);
}

/** @brief Reads the name of a character, who does not have to be online. */
void ReadArgument(CommandInput& input, size_t index, CharacterName& value)
{
	const auto& word = input.words[index];
	const auto player = FindOnlinePlayer(input, word);
	value = CharacterName {player ? player->name : word};
	if (!player && input.search == PlayerSearch::Id)
		RejectAsOffline(input, word);

	// The word can also be an ID or a part of the name, so admins see whom it is about
	if (player && input.admin && !input.admin->IsProgram() && ToLower(word) != ToLower(player->name))
		input.admin->DoPrint(std::format("Player: {}", ToNarrow(player->name)));
}
