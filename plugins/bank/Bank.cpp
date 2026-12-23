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

	const std::wstring helpText = L"Stores credits in a bank shared by all characters on your account.\n"
	                              L"\"/bank balance\" shows how many credits are in your bank.\n"
	                              L"\"/bank deposit <amount>\" moves credits from this character to your bank.\n"
	                              L"\"/bank withdraw <amount>\" moves credits from your bank to this character.";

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
		SQLite::Statement query(global->sql,
		    "INSERT INTO banks (id, bankPassword, cash) VALUES (?, '', ?) ON CONFLICT (id) DO UPDATE SET cash = cash + excluded.cash;");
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

	//! Tells the player why if they cannot currently deposit or withdraw.
	bool CanUseBank(ClientId& client)
	{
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
			const auto timePlayed = Hk::Player::GetOnlineTime(reinterpret_cast<const wchar_t*>(Players.GetActiveCharacterName(client)));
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

	// Deposit and Withdraw both take the credits from one side before adding them to the other, and put them back if adding
	// them fails. That way an error can never create credits.

	void Deposit(ClientId& client, const std::string& accountId, int64 amount)
	{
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
			AddToBalance(accountId, amount);
		}
		catch (const SQLite::Exception& ex)
		{
			Hk::Player::AddCash(client, static_cast<uint>(amount));
			AddLog(LogType::Normal, LogLevel::Err, std::format("Bank deposit failed: {}", ex.what()));
			PrintUserCmdText(client, L"Error: The bank is unavailable. Your credits have been returned.");
			return;
		}

		PrintUserCmdText(client, std::format(L"Deposited {} credits. Your bank now has {}.", ToMoneyStr(amount), ToMoneyStr(GetBalance(accountId))));
		Hk::Player::SaveChar(client);
	}

	void Withdraw(ClientId& client, const std::string& accountId, int64 amount)
	{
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

		if (!TakeFromBalance(accountId, amount))
		{
			PrintUserCmdText(client, std::format(L"Error: Your bank only has {} credits.", ToMoneyStr(GetBalance(accountId))));
			return;
		}

		if (const auto addition = Hk::Player::AddCash(client, static_cast<uint>(amount)); addition.has_error())
		{
			AddToBalance(accountId, amount);
			PrintUserCmdText(client, Hk::Err::ErrGetText(addition.error()));
			return;
		}

		PrintUserCmdText(client, std::format(L"Withdrew {} credits. Your bank now has {}.", ToMoneyStr(amount), ToMoneyStr(GetBalance(accountId))));
		Hk::Player::SaveChar(client);
	}

	void UserCmdBank(ClientId& client, const std::wstring& param)
	{
		if (SqlHelpers::IsTemporary(global->sql))
		{
			PrintUserCmdText(client, L"Error: The bank is unavailable.");
			return;
		}

		const auto action = ToLower(GetParam(param, L' ', 0));
		const auto accountId = wstos(Players.FindAccountFromClientID(client)->wszAccId);

		if (action == L"balance")
		{
			PrintUserCmdText(client, std::format(L"Your bank has {} credits.", ToMoneyStr(GetBalance(accountId))));
			return;
		}

		const auto amountParam = GetParam(param, L' ', 1);
		const int64 amount = amountParam.empty() ? 0 : MultiplyUIntBySuffix(amountParam);
		if ((action != L"deposit" && action != L"withdraw") || amount == 0)
		{
			PrintUserCmdText(client, helpText);
			return;
		}

		if (!CanUseBank(client))
			return;

		if (action == L"deposit")
			Deposit(client, accountId, amount);
		else
			Withdraw(client, accountId, amount);
	}

	const std::vector commands = {{CreateUserCommand(L"/bank", L"<balance/deposit/withdraw> [amount]", UserCmdBank, helpText)}};
} // namespace Plugins::Bank

using namespace Plugins::Bank;

// REFL_AUTO must be global namespace
REFL_AUTO(type(Config), field(cashThreshold), field(blockedSystems), field(minimumTime));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Bank");
	pi->shortName("bank");
	pi->mayUnload(true);
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
