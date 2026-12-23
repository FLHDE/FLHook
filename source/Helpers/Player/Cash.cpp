#include "Helpers/Player/Player.hpp"
#include "Features/OfflineChanges.hpp"

namespace Hk::Player
{
	cpp::result<const uint, Error> GetCash(const std::variant<uint, std::wstring>& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX)
		{
			if (Client::IsInCharSelectMenu(client))
				return cpp::fail(Error::CharacterNotSelected);

			int cash = 0;
			pub::Player::InspectCash(client, cash);
			return static_cast<uint>(cash);
		}

		if (!player.index())
			return cpp::fail(Error::InvalidClientId);

		return ReadFromCharFile(player, [](const std::string& file) { return static_cast<uint>(IniGetI(file, "Player", "money", -1)); });
	}

	cpp::result<void, Error> AdjustCash(const std::variant<uint, std::wstring>& player, int iAmount)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client != UINT_MAX && !Client::IsInCharSelectMenu(client))
		{
			pub::Player::AdjustCash(client, iAmount);
			return {};
		}

		if (!player.index())
		{
			return cpp::fail(client == UINT_MAX ? Error::InvalidClientId : Error::CharacterNotSelected);
		}

		const auto file = GetCharFilePath(player);
		if (file.has_error())
			return cpp::fail(file.error());

		const std::string& path = file.value();

		// Without the space before the value, Ioncross Server Operator cannot read the file
		OfflineChanges::EditCharFile(path, [&] { IniWrite(path, "Player", "money", " " + std::to_string(IniGetI(path, "Player", "money", -1) + iAmount)); });

		// The server reads the save files of an account only when it logs in. If it is online, the cash is added once the player selects this character.
		const auto& character = std::get<std::wstring>(player);
		const auto acc = Hk::Client::GetAccountByCharName(character);
		if (const auto accountClient = Client::GetClientIdFromAccount(acc.value()); accountClient.has_value())
		{
			auto& moneyFixes = ClientInfo[accountClient.value()].lstMoneyFix;
			const MONEY_FIX moneyFix {ToLower(character), static_cast<uint>(iAmount)};
			if (const auto existing = std::ranges::find(moneyFixes, moneyFix); existing != moneyFixes.end())
				existing->uAmount += moneyFix.uAmount;
			else
				moneyFixes.push_back(moneyFix);
		}

		return {};
	}

	cpp::result<void, Error> AddCash(const std::variant<uint, std::wstring>& player, uint uAmount)
	{
		return AdjustCash(player, static_cast<int>(uAmount));
	}

	cpp::result<void, Error> RemoveCash(const std::variant<uint, std::wstring>& player, uint uAmount)
	{
		return AdjustCash(player, -static_cast<int>(uAmount));
	}
} // namespace Hk::Player
