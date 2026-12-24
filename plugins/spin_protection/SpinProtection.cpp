/**
 * @date Feb 2010
 * @author Cannon, ported by Raikkonen
 * @defgroup SpinProtection Spin Protection
 * @brief
 * The plugin tries to normalize the multiplayer specific unnatural physics.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "spinImpulseMultiplier": -1.0,
 *     "spinProtectionMass": 180.0
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

// Includes
#include "SpinProtection.h"

namespace Plugins::SpinProtection
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	// Load configuration file
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
	}

	void SPObjCollision(struct SSPObjCollisionInfo const& ci, ClientId& client)
	{
		// If spin protection is off, do nothing.
		if (ci.iColliderObjectId == 0 || global->config->spinProtectionMass == -1.0f)
			return;

		// Both can be destroyed by the collision
		const auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
			return;

		const auto mass = Hk::Solar::GetMass(ship.value());
		const auto targetMass = Hk::Solar::GetMass(ci.iColliderObjectId);
		if (mass.has_error() || targetMass.has_error())
			return;

		// Don't do spin protect unless the hit ship is big, and 2 times larger than the hitter
		const float clientMass = mass.value();
		if (targetMass.value() < global->config->spinProtectionMass || targetMass.value() < clientMass * 2)
			return;

		auto motion = Hk::Solar::GetMotion(ci.iColliderObjectId);
		if (motion.has_error())
		{
			Console::ConWarn(wstos(Hk::Err::ErrGetText(motion.error())));
			return;
		}
		auto [V1, V2] = motion.value();
		// crash prevention in case of null vectors
		if (V1.x == 0.0f && V1.y == 0.0f && V1.z == 0.0f && V2.x == 0.0f && V2.y == 0.0f && V2.z == 0.0f)
			return;
		V1.x *= global->config->spinImpulseMultiplier * clientMass;
		V1.y *= global->config->spinImpulseMultiplier * clientMass;
		V1.z *= global->config->spinImpulseMultiplier * clientMass;
		V2.x *= global->config->spinImpulseMultiplier * clientMass;
		V2.y *= global->config->spinImpulseMultiplier * clientMass;
		V2.z *= global->config->spinImpulseMultiplier * clientMass;
		pub::SpaceObj::AddImpulse(ci.iColliderObjectId, V1, V2);
	}
} // namespace Plugins::SpinProtection

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
using namespace Plugins::SpinProtection;

DefaultDllMainSettings(LoadSettings);

REFL_AUTO(type(Config),
    field(spinProtectionMass, AttrHelp("Only ships with at least this mass are protected from being spun around when something hits them.")),
    field(spinImpulseMultiplier, AttrHelp("How strong the protection is. It works against the spin, so this is a negative number.")));

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Spin Protection");
	pi->shortName("spin_protection");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__SPObjCollision, &SPObjCollision);
}
