# Help us test

re-roborumble is an unofficial fan-made engine for Robo Rumble, and it gets better with every fan who tries it. You need your own copy of the game and an evening. The best testers are people who remember how Robo Rumble played.

The automated tests know that a mission can be won. They do not know whether a fight feels right. That is what we ask you for.

## How it works

1. For Windows or Linux, download a [release](https://github.com/maluramichael/re-roborumble/releases/latest) and follow the [manual](manual.md). On macOS, [build from source](macos.md).
2. Pick a mission from the table. To get there, turn on "Cheats" on the page Game of the launcher, start the game and press `F10`: the teleporter in the tab Cheats takes you into any mission, from the main menu or out of another one. You choose whether you keep your purchases, start as in a new game or get everything ([manual](manual.md#settings-menu-and-teleporter)).
3. Play it next to the original: the real game if you can run it, otherwise the video.
4. [Open an issue](https://github.com/maluramichael/re-roborumble/issues/new/choose) and tell us what differs. "Everything felt right" is a useful report too.

You do not have to finish a mission. Ten minutes in one mission, looked at closely, help more than a quick run through all of them.

## What can be played

**Red Star** has all 16 missions, with its films and credits. **Terraflux** missions 1 to 7 have their rules and opponents. Mission 8 opens after you win mission 7, and missions 8 to 16 still lack their rules and opponents. To test **Storm Drain**, select **Play Storm Drain** in the launcher.

The video links go to MaeL's playthrough of the Red Star campaign in the English version.

| Mission | What happens | Video |
|---|---|---|
| 1 | Destroy every enemy, with few losses | [12:45](https://www.youtube.com/watch?v=1LJczjHetI0&t=765s) |
| 2 | The enemy has a base and builds | [28:23](https://www.youtube.com/watch?v=1LJczjHetI0&t=1703s) |
| 3 | One kind of robot only, alien bonuses on the map | [3:14](https://www.youtube.com/watch?v=ZrDO193T3NM&t=194s) |
| 4 | A convoy: destroy the escort, spare the carrier | [2:37](https://www.youtube.com/watch?v=wWcAR8Y7DLw&t=157s) |
| 5 | Water, fans and their switches, rain | [1:21](https://www.youtube.com/watch?v=pd-rxaeu_N4&t=81s) |
| 6 | Your base cannot be held, one robot | [2:09](https://www.youtube.com/watch?v=s0A3wv_Lu7s&t=129s) (the first try is lost, the next one follows) |
| 7 | Two enemy bases and a gate | [12:36](https://www.youtube.com/watch?v=s0A3wv_Lu7s&t=756s) |
| 8 | Hold your own base | [1:52](https://www.youtube.com/watch?v=ap7vkeOHP5w&t=112s) |
| 9 | The enemy builds robots with alien bonuses | [13:58](https://www.youtube.com/watch?v=ap7vkeOHP5w&t=838s) |
| 10 | A fortress that sends hovercrafts | [0:12](https://www.youtube.com/watch?v=89ZyOWmR6ZY&t=12s) |
| 11 | Three bases that send cubes | [21:44](https://www.youtube.com/watch?v=89ZyOWmR6ZY&t=1304s) |
| 12 | A hunt: the enemies flee | [0:07](https://www.youtube.com/watch?v=5qez9B91dJc&t=7s) |
| 13 | Rail cars around the enemy base | [4:59](https://www.youtube.com/watch?v=5qez9B91dJc&t=299s) |
| 14 | Snow, narrow ways, a base that heals | [19:29](https://www.youtube.com/watch?v=5qez9B91dJc&t=1169s) |
| 15 | Alien weapons on both sides | [30:45](https://www.youtube.com/watch?v=5qez9B91dJc&t=1845s) |
| 16 | The aliens walk to the super weapon | [0:36](https://www.youtube.com/watch?v=uvcJosa0dFw&t=36s) |

## What to look at

**Feel.** Do your robots answer the way you remember: selecting, ordering, turning, walking around each other? Does the camera scroll, turn, zoom and tilt the way it did?

**Speed.** How long does a robot take from one landmark to the next? How fast do rockets and missiles fly? How long does building a robot take, and how quickly does a weapon fire?

**Health and damage.** How many hits does a robot take, from which weapon, on which legs? How many until a base loses a stage? What do the boosters change?

**Mechanics.** Weapons and legs, boosters, alien bonuses, water, acid, fans, gates, switches, rail cars, the shop and the slot machine. Does anything work that should not, or the other way round?

**Enemies.** Do they stand where they stood, in the same number? When do they notice you, what do they build, when do they attack?

**The mission.** Goals, messages, films, sounds and music: at the right moment, in the right order? Do winning and losing work, and the report after it?

**Languages.** The game is sold in German, English and Polish. The engine has been developed against the German releases, so English and Polish are untried. Are texts and speech in your language? Is anything cut off, missing, or are letters with accents broken?

## What a good report has

- the mission and roughly where you were
- what happens here, and what the original does
- how you know: the real game, a video with the time, or your memory. Memory is fine, just say so
- a screenshot or a short clip if something can be seen
- the commit you built (`git rev-parse --short HEAD`), your system, and whether your game is the CD, GOG or Steam version
- the language of your game

Numbers beat adjectives, but a feeling is a start. "The rockets seem too slow" is enough for us to go and measure it. If you can measure it yourself: "from my base to the gate, 9 seconds in the original, 7 here".

Errors are written to `roborumble.log` next to the program. Please do not attach files of the game. Screenshots and clips are fine.

Whoever sends a report that helps gets a place with their avatar in the [README](../README.md#contributors), if they like. Just say so in the issue.

## Also wanted

- Does it run with the English or Polish GOG version, or the Steam version?
- Does it run on a real Windows XP machine?
- Does the [macOS build](macos.md) work on your Mac? (that page is in German)
