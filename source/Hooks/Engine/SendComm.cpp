#include "Hooks/Engine/Engine.hpp"

FunctionDetour<decltype(&pub::SpaceObj::SendComm)> IEngineHook::sendCommDetour(pub::SpaceObj::SendComm);
PatchList IEngineHook::callsignPatches;

/** @brief Replaces the function that sends a voice line. */
int IEngineHook::SendComm(uint fromShipId, uint toShipId, uint voiceId, const Costume* costume, uint infocardId, uint* unknown1, int unknown2, uint infocardId2,
    float unknown3, bool unknown4)
{
	if (auto* ship = static_cast<CShip*>(CObject::Find(toShipId, CObject::Class::CSHIP_OBJECT)); ship)
	{
		if (ship->is_player())
		{
			const auto client = ship->GetOwnerPlayer();

			const auto& info = ClientInfo[client];
			const auto* config = FLHookConfig::GetConst();

			const HMODULE content = GetModuleHandle("content.dll");
			constexpr DWORD factionOffset = 0x6fb632c + 18 - 0x6ea0000;
			constexpr DWORD numberOffset1 = 0x6eeb49b - 0x6ea0000;
			constexpr DWORD numberOffset2 = 0x6eeb523 + 1 - 0x6ea0000;
			constexpr DWORD formationOffset = 0x6fb7524 + 25 - 0x6ea0000;

			const auto playerFactionAddress = ModuleAddress(content, factionOffset);
			const auto playerNumber1 = ModuleAddress(content, numberOffset1);
			const auto playerNumber2 = ModuleAddress(content, numberOffset2);
			const auto playerFormation = ModuleAddress(content, formationOffset);

			// Including the end of the string, or the rest of a longer one would remain behind it.
			const auto writeText = [](char* address, const std::string& text) {
				callsignPatches.Write(address, std::vector<byte>(text.c_str(), text.c_str() + text.size() + 1));
			};

			callsignPatches.Undo(); // the callsign of the player before
			if (!config->callsign.disableRandomisedFormations)
			{
				// mov edx, (the number)
				callsignPatches.Write(playerNumber1, {0xBA});
				callsignPatches.WriteValue(playerNumber1 + 1, info.formationNumber1);
				callsignPatches.Write(playerNumber1 + 5, {0x90, 0x90, 0x90});
				callsignPatches.WriteValue(playerNumber2, static_cast<byte>(info.formationNumber2));
				writeText(playerFormation, std::format("{:02}", info.formationTag));
			}

			if (!config->callsign.disableUsingAffiliationForCallsign)
			{
				// Without its _grp the faction has to fit into the space of "player".
				std::string faction = "player";
				if (const auto affiliation = Hk::Player::GetAffiliation(client);
				    affiliation.has_value() && affiliation.value().ends_with(L"_grp") && affiliation.value().size() <= 10)
				{
					faction = ToNarrow(affiliation.value().substr(0, affiliation.value().size() - 4));
				}

				writeText(playerFactionAddress, faction);
			}
		}

		ship->Release();
	}

	sendCommDetour.UnDetour();
	const int result =
	    sendCommDetour.GetOriginalFunc()(fromShipId, toShipId, voiceId, costume, infocardId, unknown1, unknown2, infocardId2, unknown3, unknown4);
	sendCommDetour.Detour(SendComm);
	return result;
}
