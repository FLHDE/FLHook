#pragma once

#include <FLHook.hpp>

namespace Plugins::DynamicMissions
{
	/** @brief The missions of the story, under the names that content.dll has for them. */
	enum class StoryMission
	{
		Mission_01a,
		Mission_01b,
		Mission_02,
		Mission_03,
		Mission_04,
		Mission_05,
		Mission_06,
		Mission_07,
		Mission_08,
		Mission_09,
		Mission_10,
		Mission_11,
		Mission_12,
		Mission_13
	};

	/** @brief What happens in a mission. */
	enum class MissionEvent
	{
		Accepted = 1,
		Completed = 3
	};

	/** @brief A mission tells this object how it is going. content.dll calls the first virtual function, so there must not be another one before it. */
	class MissionListener final
	{
	  public:
		/**
		 * @brief Called by the game when something happens in a mission.
		 * @param event What has happened.
		 * @param mission Which of the missions of the story it is.
		 * @param controllerId The mission.
		 */
		virtual void OnMissionEvent(MissionEvent event, int mission, uint controllerId);
	};

	/** @brief What content.dll needs to create a mission of the story. */
	struct StoryParams : pub::Controller::CreateParms
	{
		MissionListener* listener;
	};

	/** @brief The start of a mission in content.dll. */
	struct Mission
	{
		void* vtable;
		uint controllerId;
	};

	/** @brief The action Act_DebugMsg in content.dll. */
	struct DebugMessageAction
	{
		void* vtable;
		Mission* mission;
		uint name;
		uint textLength;
		char text[128];
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/dynamic_missions.json"; }

		bool showTriggers = false;
		SETTING(showTriggers, "Shows in the console and to the player which triggers of the mission are activated.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;

		// The controller of the mission that is running, or 0. The other fields are about that mission.
		uint controllerId = 0;
		uint client = 0;
		std::wstring characterName;
		StoryMission mission {};
		std::map<uint, std::string> triggerNames;

		// The changes to content.dll. They are made when the first mission is started.
		std::optional<PatchList> patches;

		/** @brief Ends the mission before the plugin is unloaded, because content.dll must not call it afterwards. */
		~Global()
		{
			if (controllerId)
				pub::Controller::Destroy(controllerId);
		}
	};
} // namespace Plugins::DynamicMissions
