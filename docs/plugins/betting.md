# Betting

<!-- description of betting -->
Players can bet credits on a duel, or on a free-for-all with everyone in the system. The winner gets the pot.
<!-- end -->

**A duel:** Target a player and type `/duel 10000`. If they answer with `/duel accept`, both pay 10,000 credits. Whoever destroys the other gets 20,000.

**A free-for-all:** Type `/ffa 10000`. Everyone in the system is invited, and joins with `/ffa accept`. The last one who is alive gets the pot. If nobody joins, `/ffa cancel` returns the credits.

Docking, disconnecting and going back to the character selection count as giving up.

The plugin has no settings.

## Commands

<!-- commands of betting -->
### For players

| Command | What it does |
| --- | --- |
| `/duel <amount>` | Challenges the player that you have targeted to a duel. Both of you pay this amount, and the winner gets it all. |
| `/duel accept` | Accepts a duel, and pays the amount. |
| `/duel cancel` | Ends a duel. Once it is accepted, you lose it like this. |
| `/ffa <amount>` | Starts a free-for-all, and invites everyone in the system. Each player pays this amount, and the last one who is alive gets it all. |
| `/ffa accept` | Joins the free-for-all in this system. |
| `/ffa cancel` | Leaves the free-for-all. You don't get your credits back. |
<!-- end -->
