#include "Test.hpp"

using Answers = std::vector<std::pair<uint, DOCK_HOST_RESPONSE>>;

/** @brief Writes down what stations answer to ships that want to dock, instead of letting them dock. */
class DockListener
{
	static inline Answers answers_;
	PatchList patches_;

  public:
	DockListener()
	{
		using Dock = int(__cdecl*)(const uint&, const uint&, int, DOCK_HOST_RESPONSE);
		const Dock listen = [](const uint& ship, const uint&, int, DOCK_HOST_RESPONSE answer) {
			answers_.emplace_back(ship, answer);
			return 0;
		};
		patches_.ReplacePointer(CONTENT_ADDR(0x11358C), listen);
		answers_.clear();
	}

	/**
	 * @brief Lets a ship ask a station for permission to dock, as its pilot does it.
	 * @param ship The ship.
	 * @return The answers to this ship and to others.
	 */
	Answers Ask(uint ship) const
	{
		answers_.clear();
		pub::SpaceObj::DockRequest(ship, CreateID("li01_01"));
		Wait(2);
		return answers_;
	}
};

TEST_CASE("Npcs: what was destroyed does not exist any more, even if the server still knows it for a moment")
{
	const uint ship = CreateNpc("li_n_grp");
	CHECK(Hk::Solar::Exists(ship));
	CHECK(Hk::Solar::Exists(CreateID("li01_01")));
	CHECK_FALSE(Hk::Solar::Exists(0));
	pub::SpaceObj::Destroy(ship, DestroyType::VANISH);
	CHECK(FindShip(ship));
	CHECK_FALSE(Hk::Solar::Exists(ship));
}

TEST_CASE("Npcs: only ships of the traffic can dock")
{
	const DockListener station;
	const uint stranger = CreateNpc("li_n_grp");
	CHECK(station.Ask(stranger) == Answers {{stranger, DOCK}}); // here, it means that the game does not know the ship
	pub::SpaceObj::Destroy(stranger, DestroyType::VANISH);

	const uint ship = CreateNpc("li_n_grp");
	CHECK(Hk::Npcs::AddToTraffic(ship).has_value());
	CHECK(Hk::Npcs::AddToTraffic(ship).has_value());
	CHECK(station.Ask(ship) == Answers {{ship, PROCEED_DOCK}});

	pub::SpaceObj::Destroy(ship, DestroyType::VANISH);
	Wait(1);
	CHECK(Hk::Npcs::AddToTraffic(ship).error() == Error::InvalidShip);
	CHECK(Hk::Npcs::AddToTraffic(CreateID("li01_01")).error() == Error::InvalidShip);
}

TEST_CASE("Npcs: ships of a wing dock together")
{
	constexpr int IS_WAITING = 6;
	const DockListener station;
	std::array<uint, 4> ships {};
	for (uint& ship : ships)
	{
		ship = CreateNpc("li_n_grp");
		CHECK(Hk::Npcs::AddToTraffic(ship).has_value());
	}
	const auto [leader, first, second, stranger] = ships;
	for (const uint ship : {leader, first, second})
		Hk::Npcs::SetWing(ship, leader);
	Hk::Npcs::SetWing(second, 0);

	// While the leader docks, the game lets the others wait until it is their turn
	CHECK(station.Ask(leader) == Answers {{leader, PROCEED_DOCK}});
	CHECK(pub::AI::get_behavior_id(first) == IS_WAITING);
	CHECK(pub::AI::get_behavior_id(second) != IS_WAITING);
	CHECK(pub::AI::get_behavior_id(stranger) != IS_WAITING);
	for (const uint ship : ships)
		pub::SpaceObj::Destroy(ship, DestroyType::VANISH);
}
