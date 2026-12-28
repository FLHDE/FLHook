#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Counts the credits of a character, who does not have to be online. */
	cpp::result<const uint, Error> GetCash(const PlayerRef& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX)
		{
			if (Client::IsInCharSelectMenu(client))
				return cpp::fail(Error::CharacterNotSelected);

			int cash = 0;
			pub::Player::InspectCash(client, cash);
			return static_cast<uint>(cash);
		}

		if (std::holds_alternative<uint>(player))
			return cpp::fail(Error::InvalidClientId);

		return ReadFromCharFile(player, [](const std::string& file) { return static_cast<uint>(IniGetI(file, "Player", "money", -1)); });
	}

	/** @brief Gives credits to a character or takes them away. */
	cpp::result<void, Error> AdjustCash(const PlayerRef& player, int amount)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client != UINT_MAX && !Client::IsInCharSelectMenu(client))
		{
			pub::Player::AdjustCash(client, amount);
			return {};
		}

		if (std::holds_alternative<uint>(player))
		{
			return cpp::fail(client == UINT_MAX ? Error::InvalidClientId : Error::CharacterNotSelected);
		}

		const auto& character = std::get<std::wstring>(player);
		const auto account = Hk::Client::GetAccountByCharName(character);
		if (account.has_error())
			return cpp::fail(account.error());

		const auto file = GetCharFilePath(player);
		if (file.has_error())
			return cpp::fail(file.error());

		const std::string& path = file.value();

		// Without the space before the value, Ioncross Server Operator cannot read the file
		OfflineChanges::EditCharFile(path, [&] { IniWrite(path, "Player", "money", " " + std::to_string(IniGetI(path, "Player", "money", -1) + amount)); });

		// The server reads the save files of an account only when it logs in. If it is online, the cash is added once the player selects this character.
		if (const auto accountClient = Client::GetClientIdFromAccount(account.value()); accountClient.has_value())
		{
			auto& moneyFixes = ClientInfo[accountClient.value()].moneyFixes;
			const MoneyFix moneyFix {ToLower(character), static_cast<uint>(amount)};
			if (const auto existing = std::ranges::find(moneyFixes, moneyFix); existing != moneyFixes.end())
				existing->amount += moneyFix.amount;
			else
				moneyFixes.push_back(moneyFix);
		}

		return {};
	}

	/** @brief Gives a character credits, all of them or none if the character would have more than the server allows. */
	cpp::result<void, Error> AddCash(const PlayerRef& player, uint amount)
	{
		const auto cashBefore = GetCash(player);
		if (cashBefore.has_error())
			return cpp::fail(cashBefore.error());

		if (const auto addition = AdjustCash(player, static_cast<int>(amount)); addition.has_error())
			return addition;

		const auto cashAfter = GetCash(player);
		if (cashAfter.has_error())
			return cpp::fail(cashAfter.error());

		// The server silently drops what is above its limit.
		if (const uint added = cashAfter.value() - cashBefore.value(); added != amount)
		{
			AdjustCash(player, -static_cast<int>(added));
			return cpp::fail(Error::TooManyCredits);
		}
		return {};
	}

	/** @brief Takes credits from a character. */
	cpp::result<void, Error> RemoveCash(const PlayerRef& player, uint amount)
	{
		return AdjustCash(player, -static_cast<int>(amount));
	}

	/** @brief Checks whether a player has this many credits, and tells them if not. */
	bool CanPay(ClientId client, uint amount)
	{
		const auto cash = GetCash(client);
		if (cash.has_value() && cash.value() >= amount)
			return true;

		PrintUserCmdText(client,
		    cash.has_error() ? Err::ErrGetText(cash.error())
		                     : std::format(L"This costs {} credits, but you only have {}.", ToMoneyStr(amount), ToMoneyStr(cash.value())));
		return false;
	}

	/** @brief Moves credits from one player to another, and saves both. */
	cpp::result<void, Error> GiveCash(ClientId from, ClientId to, uint amount)
	{
		if (ClientInfo[from].tradePartner || ClientInfo[to].tradePartner)
			return cpp::fail(Error::PlayerIsTrading);

		// When the server saves a docked player, it runs the same checks. If they fail, it kicks the player without saving, so a sender
		// who isn't checked before would get the cash back that the target has already received.
		for (const ClientId client : {from, to})
		{
			if (const auto check = AntiCheat(client); check.has_error())
			{
				AddCheaterLog(client, std::format("Failed the check before a transfer of {} credits", amount));
				return check;
			}
		}

		if (const auto addition = AddCash(to, amount); addition.has_error())
			return addition;

		RemoveCash(from, amount);
		SaveChar(from);
		SaveChar(to);
		return {};
	}
} // namespace Hk::Player
