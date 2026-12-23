#include "Mark.h"

namespace Plugins::Mark
{
	void UserCmd_MarkObj(ClientId client)
	{
		auto target = Hk::Player::GetTarget(client);
		if (target.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(target.error()));
			return;
		}
		char err = MarkObject(client, target.value());
		switch (err)
		{
			case 0:
				PrintUserCmdText(client, L"OK");
				break;
			case 1:
				PrintUserCmdText(client, L"Error: You must have something targeted to mark it.");
				break;
			case 2:
				PrintUserCmdText(client, L"Error: You cannot mark cloaked ships.");
				break;
			case 3:
				PrintUserCmdText(client, L"Error: Object is already marked.");
				break;
		}
	}

	void UserCmd_UnMarkObj(ClientId client)
	{
		auto target = Hk::Player::GetTarget(client);
		if (target.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(target.error()));
			return;
		}
		char err = UnMarkObject(client, target.value());
		switch (err)
		{
			case 0:
				PrintUserCmdText(client, L"OK");
				break;
			case 1:
				PrintUserCmdText(client, L"Error: You must have something targeted to unmark it.");
				break;
			case 2:
				PrintUserCmdText(client, L"Error: Object is not marked.");
				break;
		}
	}

	void UserCmd_UnMarkAllObj(ClientId client)
	{
		UnMarkAllObjects(client);
	}

	void UserCmd_MarkObjGroup(ClientId client)
	{
		const auto target = Hk::Player::GetTarget(client);
		if (target.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(target.error()));
			return;
		}

		MarkObject(client, target.value());

		const auto lstMembers = Hk::Player::GetGroupMembers(client);

		if (lstMembers.has_error())
		{
			return;
		}

		for (const auto& [groupClient, _] : lstMembers.value())
		{
			if (global->Mark[groupClient].IgnoreGroupMark || Hk::Client::IsInCharSelectMenu(groupClient))
				continue;

			// Nobody gets their own ship marked
			if (const auto ship = Hk::Player::GetShip(groupClient); ship.has_value() && ship.value() == target.value())
				continue;

			MarkObject(groupClient, target.value());
		}
	}

	void UserCmd_UnMarkObjGroup(ClientId client)
	{
		const auto target = Hk::Player::GetTarget(client);
		if (target.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(target.error()));
			return;
		}

		UnMarkObject(client, target.value());

		const auto lstMembers = Hk::Player::GetGroupMembers(client);
		if (lstMembers.has_error())
		{
			return;
		}

		for (const auto& [groupClient, _] : lstMembers.value())
		{
			UnMarkObject(groupClient, target.value());
		}
	}

	/** @ingroup Mark
	 * @brief Saves a setting of the client's character. LoadUserCharSettings reads it again.
	 */
	static void SaveUserCharSetting(ClientId client, const std::string& key, const std::string& value)
	{
		const auto fileName = Hk::Client::GetCharFileName(client);
		if (fileName.has_error())
			return;

		const auto dir = Hk::Client::GetAccountDirName(Players.FindAccountFromClientID(client));
		IniWrite(CoreGlobals::c()->accPath + wstos(dir) + "\\flhookuser.ini", "general_" + wstos(fileName.value()), key, value);
	}

	void UserCmd_SetIgnoreGroupMark(ClientId client, bool ignore)
	{
		global->Mark[client].IgnoreGroupMark = ignore;
		SaveUserCharSetting(client, "ignoregroupmarkenabled", ignore ? "yes" : "no");
		PrintUserCmdText(client, ignore ? L"Ignoring marks from the group" : L"Accepting marks from the group");
	}

	void UserCmd_AutoMark(ClientId client, bool enabled, std::optional<float> radiusInKm)
	{
		if (global->config->AutoMarkRadiusInM <= 0.0f) // automarking disabled
		{
			PrintUserCmdText(client, L"Command disabled");
			return;
		}

		auto& mark = global->Mark[client];
		if (radiusInKm)
		{
			mark.AutoMarkRadius = *radiusInKm * 1000;
			SaveUserCharSetting(client, "automarkradius", std::to_string(mark.AutoMarkRadius));
		}

		mark.MarkEverything = enabled;
		SaveUserCharSetting(client, "automarkenabled", mark.MarkEverything ? "yes" : "no");

		if (mark.MarkEverything)
			PrintUserCmdText(client, std::format(L"Automarking turned on within a {:.2f} KM radius", mark.AutoMarkRadius / 1000));
		else if (radiusInKm)
			PrintUserCmdText(client, std::format(L"Automarking turned off; radius changed to {:.2f} KMs", mark.AutoMarkRadius / 1000));
		else
			PrintUserCmdText(client, L"Automarking turned off");
	}
}