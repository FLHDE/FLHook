#include "Bank.h"
#include "refl.hpp"

namespace Plugins::Bank
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	constexpr uint MaximumShipValue = 2'000'000'000;

	/** @brief Reads the settings, and creates the table for the accounts if there is none yet. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->blockedSystems = CreateIDs(global->config.blockedSystems);

		// bankPassword is not used, but databases from when this was the Cash Manager plugin require it to be set.
		global->sql.exec("CREATE TABLE IF NOT EXISTS banks "
		                 "(id TEXT PRIMARY KEY NOT NULL, bankPassword TEXT NOT NULL, cash INTEGER NOT NULL DEFAULT 0);");
	}

	/**
	 * @brief Finds how many credits the bank has for an account.
	 * @param accountId The ID of the account.
	 * @return The number of credits.
	 */
	int64 GetBalance(const std::string& accountId)
	{
		SQLite::Statement query(global->sql, "SELECT cash FROM banks WHERE id = ?;");
		query.bind(1, accountId);
		return query.executeStep() ? query.getColumn(0).getInt64() : 0;
	}

	/**
	 * @brief Adds credits to the bank account.
	 * @param accountId The ID of the account.
	 * @param amount The number of credits.
	 */
	void AddToBalance(const std::string& accountId, int64 amount)
	{
		SQLite::Statement query(
		    global->sql, "INSERT INTO banks (id, bankPassword, cash) VALUES (?, '', ?) ON CONFLICT (id) DO UPDATE SET cash = cash + excluded.cash;");
		query.bind(1, accountId);
		query.bind(2, amount);
		query.exec();
	}

	/**
	 * @brief Takes credits from the bank account.
	 * @param accountId The ID of the account.
	 * @param amount The number of credits.
	 * @return False if there are not enough. Then nothing is taken.
	 */
	bool TakeFromBalance(const std::string& accountId, int64 amount)
	{
		SQLite::Statement query(global->sql, "UPDATE banks SET cash = cash - ? WHERE id = ? AND cash >= ?;");
		query.bind(1, amount);
		query.bind(2, accountId);
		query.bind(3, amount);
		return query.exec() == 1;
	}

	/**
	 * @brief Finds the account that the player is on. Tells the player if there is no bank.
	 * @param client The player.
	 * @return The ID, or nothing if there is no bank.
	 */
	std::optional<std::string> GetAccountId(ClientId client)
	{
		if (SqlHelpers::IsTemporary(global->sql))
		{
			PrintUserCmdText(client, L"The bank is unavailable.");
			return std::nullopt;
		}

		return wstos(Players.FindAccountFromClientID(client)->wszAccId);
	}

	/**
	 * @brief Checks whether a player can deposit or withdraw now, and tells them why if not.
	 * @param client The player.
	 * @param amount The number of credits.
	 * @return True if that is the case.
	 */
	bool CanUseBank(ClientId client, int64 amount)
	{
		if (amount == 0)
		{
			PrintUserCmdText(client, L"The amount has to be more than 0.");
			return false;
		}

		if (ClientInfo[client].iTradePartner)
		{
			PrintUserCmdText(client, L"You can't use the bank while trading.");
			return false;
		}

		const auto system = Hk::Player::GetSystem(client);
		if (system.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(system.error()));
			return false;
		}

		if (const auto& blocked = global->blockedSystems; std::ranges::find(blocked, system.value()) != blocked.end())
		{
			PrintUserCmdText(client, L"You can't use the bank in this system.");
			return false;
		}

		if (global->config.minimumPlayTime > 0)
		{
			const auto timePlayed = Hk::Player::GetOnlineTime(ToWChar(Players.GetActiveCharacterName(client)));
			if (timePlayed.has_error())
			{
				PrintUserCmdText(client, Hk::Err::ErrGetText(timePlayed.error()));
				return false;
			}

			if (timePlayed.value() < static_cast<int64>(global->config.minimumPlayTime) * 60)
			{
				PrintUserCmdText(client, L"This character is too new to use the bank.");
				return false;
			}
		}

		return true;
	}

	/**
	 * @brief The command /bank balance: shows how many credits the account has in the bank.
	 * @param client The player.
	 */
	void UserCmdBalance(ClientId client)
	{
		if (const auto accountId = GetAccountId(client))
			PrintUserCmdText(client, std::format(L"Your bank has {} credits.", ToMoneyStr(GetBalance(*accountId))));
	}

	// The next two commands both take the credits from one side before adding them to the other, and put them
	// back if adding them fails. That way an error can never create credits.

	/**
	 * @brief The command /bank deposit: moves credits from the character to the bank.
	 * @param client The player.
	 * @param credits The number of credits.
	 */
	void UserCmdDeposit(ClientId client, Credits credits)
	{
		const int64 amount = credits;
		const auto accountId = GetAccountId(client);
		if (!accountId || !CanUseBank(client, amount))
			return;

		const auto cash = Hk::Player::GetCash(client);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}

		// GetCash converts the game's signed value to unsigned. Undo that, or a character in debt would look like a rich one.
		if (const int available = static_cast<int>(cash.value()); available < amount)
		{
			PrintUserCmdText(client, std::format(L"You only have {} credits.", ToMoneyStr(available)));
			return;
		}

		if (const auto removal = Hk::Player::RemoveCash(client, static_cast<uint>(amount)); removal.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(removal.error()));
			return;
		}

		try
		{
			AddToBalance(*accountId, amount);
		}
		catch (const SQLite::Exception& ex)
		{
			Hk::Player::AddCash(client, static_cast<uint>(amount));
			AddLog(LogType::Normal, LogLevel::Err, std::format("Bank deposit failed: {}", ex.what()));
			PrintUserCmdText(client, L"The bank is unavailable. Your credits have been returned.");
			return;
		}

		PrintUserCmdText(client, std::format(L"Deposited {} credits. Your bank now has {}.", ToMoneyStr(amount), ToMoneyStr(GetBalance(*accountId))));
		Hk::Player::SaveChar(client);
	}

	/**
	 * @brief The command /bank withdraw: moves credits from the bank to the character.
	 * @param client The player.
	 * @param credits The number of credits.
	 */
	void UserCmdWithdraw(ClientId client, Credits credits)
	{
		const int64 amount = credits;
		const auto accountId = GetAccountId(client);
		if (!accountId || !CanUseBank(client, amount))
			return;

		const auto shipValue = Hk::Player::GetShipValue(client);
		if (shipValue.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(shipValue.error()));
			return;
		}

		const uint threshold = global->config.maximumCharacterValue;
		if (shipValue.value() + amount > (threshold > 0 ? std::min(threshold, MaximumShipValue) : MaximumShipValue))
		{
			PrintUserCmdText(client, L"That would make your ship value too high. Withdraw less, or lower your ship value first.");
			return;
		}

		if (!TakeFromBalance(*accountId, amount))
		{
			PrintUserCmdText(client, std::format(L"Your bank only has {} credits.", ToMoneyStr(GetBalance(*accountId))));
			return;
		}

		if (const auto addition = Hk::Player::AddCash(client, static_cast<uint>(amount)); addition.has_error())
		{
			AddToBalance(*accountId, amount);
			PrintUserCmdText(client, Hk::Err::ErrGetText(addition.error()));
			return;
		}

		PrintUserCmdText(client, std::format(L"Withdrew {} credits. Your bank now has {}.", ToMoneyStr(amount), ToMoneyStr(GetBalance(*accountId))));
		Hk::Player::SaveChar(client);
	}

	const std::vector commands = {
	    PlayerCommand(L"/bank balance", L"", UserCmdBalance, L"Shows how many credits are in the bank that all characters on your account share."),
	    PlayerCommand(L"/bank deposit", L"<amount>", UserCmdDeposit, L"Moves credits from this character to your bank."),
	    PlayerCommand(L"/bank withdraw", L"<amount>", UserCmdWithdraw, L"Moves credits from your bank to this character."),
	};
} // namespace Plugins::Bank

using namespace Plugins::Bank;

REFL_AUTO(type(Config),
    field(maximumCharacterValue,
        AttrHelp("Withdrawals are refused if they would bring the total value of a character (credits, ship and cargo) above this. Characters are corrupted at "
                 "around 2 billion, so that limit applies even if this is higher or 0.")),
    field(blockedSystems, AttrPick(GameList::Systems), AttrHelp("Credits can't be deposited or withdrawn in these systems.")),
    field(minimumPlayTime,
        AttrHelp("How many minutes a character must have been played before it can use the bank, for example 60. This stops players from making new characters "
                 "just to bank their starting credits. 0 switches it off.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Bank");
	pi->shortName("bank");
	pi->description("Gives every account a bank, in which all of its characters can store credits.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
