/**
 * @date Unknown
 * @author M0tah (Ported by Raikkonen)
 * @defgroup Mark Mark
 * @brief
 * A plugin that allows players to mark objects for themselves or group
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - mark - Mark the selected object.
 * - unmark - Unmark the selected object.
 * - unmark all - Unmark all objects.
 * - mark group - Mark an object for your group.
 * - unmark group - Unmark an object for your group.
 * - set groupmarks <on/off> - Whether you get the marks of your group.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */

#include "Mark.h"

namespace Plugins::Mark
{
	constexpr uint AddSound = 2460046221;    // ui_select_add
	constexpr uint RemoveSound = 2939827141; // ui_select_remove

	std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup Mark
	 * @brief Whether the object was destroyed or has left the game. ExistsAndAlive returns 0 for the ones that do exist.
	 */
	static bool IsGone(uint object)
	{
		return pub::SpaceObj::ExistsAndAlive(object) != 0;
	}

	/** @ingroup Mark
	 * @brief Marks an object. If it is in another system, this happens when the player gets there. Returns false if it is marked already.
	 */
	static bool MarkObject(ClientId client, uint object)
	{
		auto& marks = global->marks[client];
		const bool sameSystem = Hk::Player::GetSystem(client) == Hk::Solar::GetSystemBySpaceId(object);
		auto& objects = sameSystem ? marks.objects : marks.objectsElsewhere;

		if (std::ranges::find(objects, object) != objects.end())
			return false;

		if (sameSystem)
			Hk::Player::MarkObj(client, object, 1);

		objects.push_back(object);
		Hk::Client::PlaySoundEffect(client, AddSound);
		return true;
	}

	/** @ingroup Mark
	 * @brief Removes the mark of an object. Returns false if it is not marked.
	 */
	static bool UnMarkObject(ClientId client, uint object)
	{
		auto& marks = global->marks[client];
		if (std::erase(marks.objects, object))
			Hk::Player::MarkObj(client, object, 0);
		else if (!std::erase(marks.objectsElsewhere, object))
			return false;

		Hk::Client::PlaySoundEffect(client, RemoveSound);
		return true;
	}

	/** @ingroup Mark
	 * @brief Hook on JumpInComplete. This marks objects in the new system (for example, a group member might have marked in when they were out of system).
	 */
	void JumpInComplete(uint& systemId, uint& ship)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (client.has_error())
			return;

		auto& marks = global->marks[client.value()];
		std::vector<uint> objects = std::move(marks.objects);
		objects.insert(objects.end(), marks.objectsElsewhere.begin(), marks.objectsElsewhere.end());
		std::erase_if(objects, IsGone);

		marks.objects.clear();
		marks.objectsElsewhere.clear();
		for (const auto object : objects)
		{
			if (Hk::Solar::GetSystemBySpaceId(object) == systemId)
			{
				Hk::Player::MarkObj(client.value(), object, 1);
				marks.objects.push_back(object);
			}
			else
				marks.objectsElsewhere.push_back(object);
		}
	}

	/** @ingroup Mark
	 * @brief Hook on LaunchComplete. Sets all the objects in the system to be marked.
	 */
	void LaunchComplete([[maybe_unused]] BaseId& baseId, ShipId& ship)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (client.has_error())
			return;

		auto& objects = global->marks[client.value()].objects;
		std::erase_if(objects, IsGone);
		for (const auto object : objects)
			Hk::Player::MarkObj(client.value(), object, 1);
	}

	/** @ingroup Mark
	 * @brief Hook on Disconnect. Clears everything that is known about the client.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] enum EFLConnection& connection)
	{
		global->marks[client] = {};
	}

	/** @ingroup Mark
	 * @brief Returns the file with the settings of the client's account, and the section of the client's character.
	 */
	static std::pair<std::string, std::string> GetSettingsLocation(ClientId client)
	{
		return {Hk::Client::GetAccountFolder(Players.FindAccountFromClientID(client)) + "flhookuser.ini",
		    "general_" + wstos(Hk::Client::GetCharFileName(client).value())};
	}

	/** @ingroup Mark
	 * @brief Hook on LoadUserCharSettings. Loads the character's settings from the flhookuser.ini file.
	 */
	void LoadUserCharSettings(ClientId& client)
	{
		const auto [file, section] = GetSettingsLocation(client);
		global->marks[client].ignoreGroupMarks = IniGetB(file, section, "ignoregroupmarkenabled", false);
	}

	/** @ingroup Mark
	 * @brief Returns the target of the client. Tells the client if there is none.
	 */
	static std::optional<uint> GetTargetOrTell(ClientId client)
	{
		const auto target = Hk::Player::GetTarget(client);
		if (target.has_value())
			return target.value();

		PrintUserCmdText(client, target.error() == Error::PlayerNotInSpace ? L"You have to be in space." : L"You have not targeted anything.");
		return std::nullopt;
	}

	void UserCmdMark(ClientId client)
	{
		if (const auto target = GetTargetOrTell(client))
			PrintUserCmdText(client, MarkObject(client, *target) ? L"Marked." : L"It is already marked.");
	}

	void UserCmdUnMark(ClientId client)
	{
		if (const auto target = GetTargetOrTell(client))
			PrintUserCmdText(client, UnMarkObject(client, *target) ? L"No longer marked." : L"It is not marked.");
	}

	void UserCmdUnMarkAll(ClientId client)
	{
		auto& marks = global->marks[client];
		for (const auto object : marks.objects)
			Hk::Player::MarkObj(client, object, 0);
		marks.objects.clear();
		marks.objectsElsewhere.clear();
		Hk::Client::PlaySoundEffect(client, RemoveSound);
		PrintUserCmdText(client, L"Nothing is marked now.");
	}

	void UserCmdGroupMark(ClientId client)
	{
		const auto target = GetTargetOrTell(client);
		if (!target)
			return;

		MarkObject(client, *target);
		PrintUserCmdText(client, L"Marked for your group.");

		const auto members = Hk::Player::GetGroupMembers(client);
		if (members.has_error())
			return;

		for (const auto& [member, _] : members.value())
		{
			if (global->marks[member].ignoreGroupMarks || Hk::Client::IsInCharSelectMenu(member))
				continue;

			// Nobody gets their own ship marked
			if (const auto ship = Hk::Player::GetShip(member); ship.has_value() && ship.value() == *target)
				continue;

			MarkObject(member, *target);
		}
	}

	void UserCmdGroupUnMark(ClientId client)
	{
		const auto target = GetTargetOrTell(client);
		if (!target)
			return;

		UnMarkObject(client, *target);
		PrintUserCmdText(client, L"No longer marked for your group.");

		const auto members = Hk::Player::GetGroupMembers(client);
		if (members.has_error())
			return;

		for (const auto& [member, _] : members.value())
			UnMarkObject(member, *target);
	}

	void UserCmdSetGroupMarks(ClientId client, bool isOn)
	{
		global->marks[client].ignoreGroupMarks = !isOn;
		const auto [file, section] = GetSettingsLocation(client);
		IniWrite(file, section, "ignoregroupmarkenabled", isOn ? "no" : "yes");
		PrintUserCmdText(client, isOn ? L"You get the marks of your group now." : L"You no longer get the marks of your group.");
	}

	const std::vector commands = {
	    PlayerCommand({L"/mark", L"/m"}, L"", UserCmdMark, L"Marks your target, so that you see where it is, and find it at the top of the contacts."),
	    PlayerCommand({L"/mark group", L"/gm"}, L"", UserCmdGroupMark, L"Marks your target for everyone in your group."),
	    PlayerCommand({L"/unmark", L"/um"}, L"", UserCmdUnMark, L"Removes the mark from your target."),
	    PlayerCommand({L"/unmark group", L"/gum"}, L"", UserCmdGroupUnMark, L"Removes the mark from your target for everyone in your group."),
	    PlayerCommand({L"/unmark all", L"/uma"}, L"", UserCmdUnMarkAll, L"Removes all your marks."),
	    PlayerCommand(L"/set groupmarks", L"<on/off>", UserCmdSetGroupMarks, L"Decides whether you get what others in your group mark for everyone."),
	};
} // namespace Plugins::Mark

using namespace Plugins::Mark;

DefaultDllMain();

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Mark");
	pi->shortName("mark");
	pi->mayUnload(false);
	pi->commands(&commands);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__JumpInComplete, &JumpInComplete);
	pi->emplaceHook(HookedCall::IServerImpl__LaunchComplete, &LaunchComplete);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	pi->emplaceHook(HookedCall::FLHook__LoadCharacterSettings, &LoadUserCharSettings);
}
