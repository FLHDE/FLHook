#include "Mark.hpp"

namespace Plugins::Mark
{
	constexpr uint ADD_SOUND = 2460046221;    // ui_select_add
	constexpr uint REMOVE_SOUND = 2939827141; // ui_select_remove

	const std::wstring IGNORE_GROUP = L"mark.ignore_group"; // in the file of the character

	std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Checks whether an object was destroyed or has left the game. ExistsAndAlive returns 0 for the ones that do exist.
	 * @param object The object in space.
	 * @return True if that is the case.
	 */
	static bool IsGone(uint object)
	{
		return pub::SpaceObj::ExistsAndAlive(object) != 0;
	}

	/**
	 * @brief Checks whether a ship is invisible. A mark would show where it is.
	 * @param object The object in space.
	 * @return True if that is the case.
	 */
	static bool IsCloaked(uint object)
	{
		const auto* ship = FindObject(object);
		return ship && ship->get_cloak_percentage() >= 1;
	}

	/**
	 * @brief Lets a player see the mark of an object, if the object is visible.
	 * @param client The player.
	 * @param object The object in space.
	 */
	static void ShowMark(ClientId client, uint object)
	{
		if (!IsCloaked(object))
			Hk::Player::MarkObj(client, object, 1);
	}

	/** @brief Hides the marks of ships that have cloaked, and shows them again when the ships are visible. */
	void UpdateCloaked()
	{
		std::set<uint> cloaked;
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			for (const auto object : global->marks[client].objects)
			{
				const bool isCloaked = IsCloaked(object);
				if (isCloaked)
					cloaked.insert(object);
				if (isCloaked != global->cloaked.contains(object))
					Hk::Player::MarkObj(client, object, isCloaked ? 0 : 1);
			}
		}
		global->cloaked = std::move(cloaked);
	}

	/**
	 * @brief Marks an object. If it is in another system, this happens when the player gets there.
	 * @param client The player.
	 * @param object The object in space.
	 * @return False if it is marked already.
	 */
	static bool MarkObject(ClientId client, uint object)
	{
		auto& marks = global->marks[client];
		const bool sameSystem = Hk::Player::GetSystem(client) == Hk::Solar::GetSystemBySpaceId(object);
		auto& objects = sameSystem ? marks.objects : marks.objectsElsewhere;

		if (std::ranges::find(objects, object) != objects.end())
			return false;

		if (sameSystem)
			ShowMark(client, object);

		objects.push_back(object);
		Hk::Client::PlaySoundEffect(client, ADD_SOUND);
		return true;
	}

	/**
	 * @brief Removes the mark of an object.
	 * @param client The player.
	 * @param object The object in space.
	 * @return False if it is not marked.
	 */
	static bool UnMarkObject(ClientId client, uint object)
	{
		if (auto& marks = global->marks[client]; std::erase(marks.objects, object))
			Hk::Player::MarkObj(client, object, 0);
		else if (!std::erase(marks.objectsElsewhere, object))
			return false;

		Hk::Client::PlaySoundEffect(client, REMOVE_SOUND);
		return true;
	}

	/**
	 * @brief Marks the objects in a system when a player gets there. For example, somebody in their group can have marked them before.
	 * @param systemId The system.
	 * @param ship The ship.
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
				ShowMark(client.value(), object);
				marks.objects.push_back(object);
			}
			else
				marks.objectsElsewhere.push_back(object);
		}
	}

	/**
	 * @brief Marks the objects in the system when a player undocks, because the client forgets the marks.
	 * @param baseId The base.
	 * @param ship The ship.
	 */
	void LaunchComplete([[maybe_unused]] BaseId& baseId, ShipId& ship)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (client.has_error())
			return;

		auto& objects = global->marks[client.value()].objects;
		std::erase_if(objects, IsGone);
		for (const auto object : objects)
			ShowMark(client.value(), object);
	}

	/**
	 * @brief Forgets a player who leaves the server.
	 * @param client The player.
	 * @param connection How the connection has ended.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] enum EFLConnection& connection)
	{
		global->marks[client] = {};
	}

	/**
	 * @brief Reads what the player has chosen with /set groupmarks.
	 * @param client The player.
	 */
	void LoadUserCharSettings(ClientId& client)
	{
		global->marks[client].ignoreGroupMarks = Hk::Ini::GetCharacterIniBool(client, IGNORE_GROUP);
	}

	/**
	 * @brief Finds the target of a player. Tells them if there is none.
	 * @param client The player.
	 * @return The target, or nothing.
	 */
	static std::optional<uint> GetTargetOrTell(ClientId client)
	{
		const auto target = Hk::Player::GetTarget(client);
		if (target.has_value())
			return target.value();

		PrintUserCmdText(client, target.error() == Error::PlayerNotInSpace ? L"You have to be in space." : L"You have not targeted anything.");
		return std::nullopt;
	}

	/**
	 * @brief The command /mark: marks the target.
	 * @param client The player.
	 */
	void UserCmdMark(ClientId client)
	{
		if (const auto target = GetTargetOrTell(client))
			PrintUserCmdText(client, MarkObject(client, *target) ? L"Marked." : L"It is already marked.");
	}

	/**
	 * @brief The command /unmark: removes the mark from the target.
	 * @param client The player.
	 */
	void UserCmdUnMark(ClientId client)
	{
		if (const auto target = GetTargetOrTell(client))
			PrintUserCmdText(client, UnMarkObject(client, *target) ? L"No longer marked." : L"It is not marked.");
	}

	/**
	 * @brief The command /unmark all: removes all marks of the player.
	 * @param client The player.
	 */
	void UserCmdUnMarkAll(ClientId client)
	{
		auto& marks = global->marks[client];
		for (const auto object : marks.objects)
			Hk::Player::MarkObj(client, object, 0);
		marks.objects.clear();
		marks.objectsElsewhere.clear();
		Hk::Client::PlaySoundEffect(client, REMOVE_SOUND);
		PrintUserCmdText(client, L"Nothing is marked now.");
	}

	/**
	 * @brief The command /mark group: marks the target for everyone in the group.
	 * @param client The player.
	 */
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

	/**
	 * @brief The command /unmark group: removes the mark from the target for everyone in the group.
	 * @param client The player.
	 */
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

	/**
	 * @brief The command /set groupmarks: decides whether the player gets what others mark for the group.
	 * @param client The player.
	 * @param isOn Whether the player wants to get the marks of their group.
	 */
	void UserCmdSetGroupMarks(ClientId client, bool isOn)
	{
		global->marks[client].ignoreGroupMarks = !isOn;
		Hk::Ini::SetCharacterIni(client, IGNORE_GROUP, isOn ? L"false" : L"true");
		PrintUserCmdText(client, isOn ? L"You get the marks of your group now." : L"You no longer get the marks of your group.");
	}

	const std::vector<Timer> timers = {{UpdateCloaked, 1}};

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

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Mark");
	info->SetShortName("mark");
	info->SetDescription("Players can mark objects in space for themselves or for their group, so that they stand out on the screen.");
	info->SetMayUnload(false);
	info->SetCommands(&commands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(IServerImpl__JumpInComplete, &JumpInComplete);
	info->AddHook(IServerImpl__LaunchComplete, &LaunchComplete);
	info->AddHook(IServerImpl__DisConnect, &DisConnect);
	info->AddHook(FLHook__LoadCharacterSettings, &LoadUserCharSettings, After);
}
