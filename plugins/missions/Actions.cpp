#include "Actions.hpp"

/** @brief What triggers can do. */
namespace Plugins::Missions
{
	Action ForPlayers(uint label, const std::function<void(Mission&, ClientId)>& action)
	{
		return [label, action](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, label, activator))
			{
				if (member.isPlayer && IsPlaying(member.id))
					action(mission, member.id);
			}
		};
	}

	Action ForObjects(uint name, bool withPlayers, const std::function<void(Mission&, uint)>& action)
	{
		return [name, withPlayers, action](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				const uint object = withPlayers || !member.isPlayer ? GetSpaceId(member) : 0;
				if (object)
					action(mission, object);
			}
		};
	}

	uint ReadId(Values& values, const char* what, const std::function<bool(uint)>& exists)
	{
		const std::string name = values.ReadText();
		const uint id = CreateID(name.c_str());
		values.Check(!name.empty() && exists(id), what, name);
		return id;
	}

	Action ReadAction(const std::string& name, Values& values)
	{
		for (const auto* readers : {&GetTriggerActions(), &GetPlayerActions(), &GetMessageActions(), &GetSpaceActions()})
		{
			if (const auto reader = readers->find(name); reader != readers->end())
				return reader->second(values);
		}
		values.AddMistake(std::format("there is no action with the name 'Act_{}'.", name));
		return nullptr;
	}
} // namespace Plugins::Missions
