#pragma once

#include <FLHook.hpp>
#include <plugin.h>

namespace Plugins::Mark
{
	typedef void (*_TimerFunc)();

	//! Structs
	struct MARK_INFO
	{
		bool MarkEverything;
		bool IgnoreGroupMark;
		float AutoMarkRadius;
		std::vector<uint> MarkedObjects;
		std::vector<uint> DelayedSystemMarkedObjects;
		std::vector<uint> AutoMarkedObjects;
		std::vector<uint> DelayedAutoMarkedObjects;
	};

	struct DELAY_MARK
	{
		uint iObj;
		mstime time;
	};

	struct TIMER
	{
		_TimerFunc proc;
		mstime IntervalMS;
		mstime LastCall;
	};

	// Reflectable config
	struct Config final : Reflectable
	{
		std::string File() override { return "config/mark.json"; }

		//! Radius within which all targets get marked, if autoMark is enabled.
		float AutoMarkRadiusInM = 2000;
	};

	// Functions
	char MarkObject(ClientId client, uint iObject);
	void UnMarkAllObjects(ClientId client);
	char UnMarkObject(ClientId client, uint iObject);

	void UserCmd_AutoMark(ClientId client, bool enabled, std::optional<float> radiusInKm);
	void UserCmd_MarkObj(ClientId client);
	void UserCmd_MarkObjGroup(ClientId client);
	void UserCmd_SetIgnoreGroupMark(ClientId client, bool ignore);
	void UserCmd_UnMarkObj(ClientId client);
	void UserCmd_UnMarkObjGroup(ClientId client);
	void UserCmd_UnMarkAllObj(ClientId client);

	void TimerMarkDelay();
	void TimerSpaceObjMark();

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;

		// Other fields
		ReturnCode returncode = ReturnCode::Default;

		MARK_INFO Mark[250];
		std::list<DELAY_MARK> DelayedMarks;
		std::list<TIMER> Timers;
	};

	extern std::unique_ptr<Global> global;
} // namespace Plugins::Mark