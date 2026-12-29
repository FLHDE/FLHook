# Mistakes of the Game

FLServer has some mistakes that nobody has corrected since 2003. FLHook corrects those that are known, without any plugin.

## Crashes

FLHook catches known crashes of FLServer, and writes them to `EXE\logs\crashes.log`. Players don't notice anything. This can't be switched off.

One of these mistakes locked players out: with several characters and a lot of different cargo, the server could crash each time they logged in. With FLHook they can play again, and nothing has to be deleted from their characters.

Characters could also be lost: the game deletes the old file of a character before it puts the new one in its place, and doesn't check if that works. If a virus scanner was just looking at the file, the player got back an old character, or none at all. FLHook replaces the file in one step, and tries again for a moment. If it still doesn't work, the old file stays and the reason is in `EXE\logs\FLHook.log`.

In case the server crashes after all, FLHook also saves characters a minute after they have picked up or dropped cargo. That way less is lost, and nobody has the same cargo twice.

## What Players Notice

These mistakes don't crash the server. Each correction can be switched off under **Game fixes** in the [settings of FLHook](reference/settings.md#game-fixes).

| What | What the game does wrong |
| --- | --- |
| Shields | When a ship or station comes into view, the game doesn't say that its shield is down or damaged. Players see a full shield, and if it doesn't recharge, that never changes. |
| Engines | The server ignores how fast a player wants to fly and that they have switched off the engine, so it calculates the power of the ship with wrong values. It also doesn't say that a ship is in cruise when somebody enters the system. |
| Jump gates | Ships that fly into a gate in cruise are still in cruise behind it, and fly on with the same speed. |
| Missions | A mission goes on after the player has selected another character. |
| Nanobots and shield batteries | Players who buy a ship that can't have any keep all they had. With FLHook, they get back the price of those that are too many. |

These corrections come from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Distances of NPCs

In the game, NPCs appear quite close to players, and are gone again soon. FLHook lets players see them from 6.5K away. Larger distances look better, but the server has more to do. You can change them under **NPCs** in the [settings of FLHook](reference/settings.md). With 0, they are as in the game.
