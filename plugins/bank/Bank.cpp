/**
 * @date July 2022
 * @author Lazrius & MrNen
 * @defgroup Bank Bank
 * @brief
 * The "Bank" plugin gives every account a bank, which its characters can use to store and share credits.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - bank balance - Show how many credits are in the bank
 * - bank deposit <amount> - Move credits from the current character to the bank
 * - bank withdraw <amount> - Move credits from the bank to the current character
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *   "cashThreshold": 1800000000,
 *   "blockedSystems": [],
 *   "minimumTime": 0
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */

#include "Bank.h"
#include "refl.hpp"

namespace Plugins::Bank
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	constexpr uint MaximumShipValue = 2'000'000'000;

	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		for (const auto& system : global->config.blockedSystems)
		{
			global->config.blockedSystemsHashed.emplace_back(CreateID(system.c_str()));
		}

		// bankPassword is not used, but databases from when this was the Cash Manager plugin require it to be set.
		global->sql.exec("CREATE TABLE IF NOT EXISTS banks "
		                 "(id TEXT PRIMARY KEY NOT NULL, bankPassword TEXT NOT NULL, cash INTEGER NOT NULL DEFAULT 0);");
	}

	int64 GetBalance(const std::string& accountId)
	{
		SQLite::Statement query(global->sql, "SELECT cash FROM banks WHERE id = ?;");
		query.bind(1, accountId);
		return query.executeStep() ? query.getColumn(0).getInt64() : 0;
	}

	void AddToBalance(const std::string& accountId, int64 amount)
	{
		SQLite::Statement query(
		    global->sql, "INSERT INTO banks (id, bankPassword, cash) VALUES (?, '', ?) ON CONFLICT (id) DO UPDATE SET cash = cash + excluded.cash;");
		query.bind(1, accountId);
		query.bind(2, amount);
		query.exec();
	}

	//! Returns false, and takes nothing, if the bank does not hold enough credits.
	bool TakeFromBalance(const std::string& accountId, int64 amount)
	{
		SQLite::Statement query(global->sql, "UPDATE banks SET cash = cash - ? WHERE id = ? AND cash >= ?;");
		query.bind(1, amount);
		query.bind(2, accountId);
		query.bind(3, amount);
		return query.exec() == 1;
	}

	//! Returns the ID of the account that the player is on. If there is no bank, tells the player and returns nothing.
	std::optional<std::string> GetAccountId(ClientId client)
	{
		if (SqlHelpers::IsTemporary(global->sql))
		{
			PrintUserCmdText(client, L"Error: The bank is unavailable.");
			return std::nullopt;
		}

		return wstos(Players.FindAccountFromClientID(client)->wszAccId);
	}

	//! Tells the player why if they cannot currently deposit or withdraw this amount.
	bool CanUseBank(ClientId client, int64 amount)
	{
		if (amount == 0)
		{
			PrintUserCmdText(client, L"Error: The amount has to be more than 0.");
			return false;
		}

		if (ClientInfo[client].iTradePartner)
		{
			PrintUserCmdText(client, L"Error: You cannot use the bank while trading.");
			return false;
		}

		const auto system = Hk::Player::GetSystem(client);
		if (system.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(system.error()));
			return false;
		}

		if (const auto& blocked = global->config.blockedSystemsHashed; std::ranges::find(blocked, system.value()) != blocked.end())
		{
			PrintUserCmdText(client, L"Error: You cannot use the bank in this system.");
			return false;
		}

		if (global->config.minimumTime > 0)
		{
			const auto timePlayed = Hk::Player::GetOnlineTime(ToWChar(Players.GetActiveCharacterName(client)));
			if (timePlayed.has_error())
			{
				PrintUserCmdText(client, Hk::Err::ErrGetText(timePlayed.error()));
				return false;
			}

			if (timePlayed.value() < static_cast<int64>(global->config.minimumTime))
			{
				PrintUserCmdText(client, L"Error: This character is too new to use the bank.");
				return false;
			}
		}

		return true;
	}

	void UserCmdBalance(ClientId client)
	{
		if (const auto accountId = GetAccountId(client))
			PrintUserCmdText(client, std::format(L"Your bank has {} credits.", ToMoneyStr(GetBalance(*accountId))));
	}

	// UserCmdDeposit and UserCmdWithdraw both take the credits from one side before adding them to the other, and put them
	// back if adding them fails. That way an error can never create credits.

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
			PrintUserCmdText(client, std::format(L"Error: You only have {} credits.", ToMoneyStr(available)));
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
			PrintUserCmdText(client, L"Error: The bank is unavailable. Your credits have been returned.");
			return;
		}

		PrintUserCmdText(client, std::format(L"Deposited {} credits. Your bank now has {}.", ToMoneyStr(amount), ToMoneyStr(GetBalance(*accountId))));
		Hk::Player::SaveChar(client);
	}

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

		const uint threshold = global->config.cashThreshold;
		if (shipValue.value() + amount > (threshold > 0 ? std::min(threshold, MaximumShipValue) : MaximumShipValue))
		{
			PrintUserCmdText(client, L"Error: That would make your ship value too high. Withdraw less, or lower your ship value first.");
			return;
		}

		if (!TakeFromBalance(*accountId, amount))
		{
			PrintUserCmdText(client, std::format(L"Error: Your bank only has {} credits.", ToMoneyStr(GetBalance(*accountId))));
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

// REFL_AUTO must be global namespace
REFL_AUTO(type(Config),
    field(cashThreshold,
        AttrHelp("Withdrawals are refused if they would bring the total value of a character (credits, ship and cargo) above this. Characters are corrupted at "
                 "around 2 billion, so that limit applies even if this is higher or 0.")),
    field(blockedSystems, AttrPick(GameList::Systems), AttrHelp("Credits can't be deposited or withdrawn in these systems.")),
    field(minimumTime,
        AttrHelp("How many seconds a character must have been played for before it can use the bank. This stops players from making new characters just to "
                 "bank their starting credits.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Bank");
	pi->shortName("bank");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
