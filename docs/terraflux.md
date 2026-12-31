# Terraflux, the second campaign

What `rr_soft.exe` (GOG 1.08) does in the 16 missions of Terraflux, called Brainpower on the box. Everything here is read from the exe or the files of the maps unless it says `assumption:`. Walkthroughs and prizes: [spielwissen.md](spielwissen.md) (German). In the code: the table `kTerraflux` and the constructor in `engine/game/world.cpp`, which mission runs which code in `engine/game/terraflux.cpp`, a mission in `engine/game/terraflux_<n>.cpp`, the view in `engine/game/mission.cpp`, the autopilot in `app/pilot/terraflux.cpp`, tests in `tests/test_terraflux.cpp` and `tests/test_terraflux<n>.cpp`.

All 16 missions load with funds, parts, bases and the robots of their `.ir`. What a setup function does beyond that stands in the section of its mission. Missions 1 to 7 are built. Of the missions from 8 on it is **not built yet**, and their computers stand still.

## The human is player 1

- The code that readies the players of a campaign mission (`0x41dd40`) asks for the side (`0xbccc20`). For Terraflux it writes 1 as the number of the human (`0xa7dac8`) and gives player 1 the side Terraflux, players 0, 2 and 3 Red Star. For Red Star it writes 0 and the sides the other way round.
- The maps agree: in `b-01`, `b-03` and `b-13` only the second base of the `.lgd` stands, and the `.ir` gives the robots with Red Star parts to player 0.
- Funds go into the player structures (`0xa7dab8` to `0xa7dac4`, at +0xc) by player number, so the second number of the table is the human's.

## Setup of the 16 missions

`0x47be10` calls the setup function: entry 20 * side + mission of the table `0x52f4f0`, missions counted from 0. The function copies two strings of `+` and `-`, weapons to `0xb99fbc` and legs to `0xb99f9c`. For Terraflux place n stands for part 8 + n: the build screen takes the numbers from `level1.ini`, `HeadB0` to `HeadB7` and `LegsB0` to `LegsB7`, which are 8 to 15 (read by `0x474f70`).

- Weapons 8 to 15: Laser, Pulse Gun, Eraser, Buzzer, Nitrogrenade, Disrupter, Whirlwind, Infector.
- Legs 8 to 15: 2-Legs, Teleporter, Jet-Pack, Spider, Jet-Car, Hovercraft, Antigraviton, Cube.

Think is the entry of the same number in `0x52f420`, the function of the computer; switches are in `0x52f590`.

| Mission | Setup | Think | Weapons | Legs | Funds of player 0 to 3 |
|---|---|---|---|---|---|
| 1 | `0x5015b0` | `0x5014a0` | `+-+-----` | `+-------` | 1600, 2350 |
| 2 | `0x502130` | `0x501630` | `++------` | `+-------` | 5000, 3000 |
| 3 | `0x502850` | `0x502700` | `+++-----` | `+--+----` | 1600, 2200 |
| 4 | `0x503090` | `0x502910` | `++-+----` | `+--+----` | 5000, 2700 |
| 5 | `0x506240` | `0x503260` | `++-++---` | `++-+----` | 10000, 2500, 10000 |
| 6 | `0x507230` | `0x5064f0` | `++-+----` | `++-++---` | 5000, 550 |
| 7 | `0x507d60` | `0x5075a0` | `++-+++--` | `++-++---` | 5000, 3000, 3000, 3000 |
| 8 | `0x508cc0` | `0x507ea0` | `--++-+--` | `---++---` | 9999, 2000, 3000, 3000 |
| 9 | `0x509440` | `0x508e30`, switches `0x5093a0` | `++++++--` | `++-+----` | 5000, 2800, 3000, 3000 |
| 10 | `0x50ac70` | `0x509590` | `++++++--` | `++-+----` | 9000, 5000, 3000, 3000 |
| 11 | `0x50b370` | `0x50ace0` | `++++++--` | `++-+----` | 5000, 5000, 3000, 3000 |
| 12 | `0x50d3c0` | `0x50c1f0`, switches `0x50ca50` | `++++++--` | `++-+----` | 5000, 1600 |
| 13 | `0x50fb00` | `0x50f8f0` | `++++++-+` | `+----++-` | 5000, 2500, 3000, 3000 |
| 14 | `0x511520` | `0x50fb90` | `++++++-+` | `+-++++--` | 5000, 1550, 3000, 3000 |
| 15 | `0x5137d0` | `0x511ab0` | `++++++++` | `++++++++` | 15000, 4200, 3000, 3000 |
| 16 | `0x5166b0` | `0x513ee0`, switches `0x515ec0` | `++++++++` | `++++++++` | 5000, 5000 |

Players without a number get nothing from the function.

**Bases.** Loading a map gives every base 3 stages and full energy (`0x410d34`), then the setup function takes some away:

- Mission 6 leaves one stage to the bases of both players (`0x507230`).
- Missions 11 and 12 leave one stage to the base of player 0 (`0x50b370`, `0x50d3c0`). The human has no base there, only the robots of the `.ir`: eleven in mission 11, one in mission 12.
- Mission 16 takes the base of the player who is not the human away (`0x5166b0`, shared by both sides).
- Mission 3 switches the bases of players 0 and 2 off and that of player 1 on (`0x502850`), which the `.lgd` says already.

Player 0 has robots of the `.ir` in missions 1 (8), 3 (44), 10 (13), 11 (11), 12 (26) and 13 (8), the human also in 14 (6). The other maps start without any.

## The build screen

Background, slots, texts and the red line of an order are those of Red Star (`0x41b640`, compared with pictures of the original, `tools/oracle/scenarios/terraflux-build.txt`). What differs:

- **Parts.** Slot n takes its number from a table by the side of the human (`0xa7da58`): weapons `0xc2351c`, legs `0xc234d4`, eight numbers a side. For Terraflux that is part 8 + n, for a click (`0x41a134`), the first choice (`0x41aec0`) and the description.
- **Brackets.** They have the colour of the player (`0xb9a098`), so the human of Terraflux, player 1, has green ones.
- **The robot in the middle.** Its place is the row of the legs' slot table by the number of the *part* (`0x41c287`). The table has eight rows, so the legs 8 to 15 read the rows behind it, which are the slots of the boosters 0 to 7 (`0x52bb50`). An oddity of the original, kept: the teleporter stands off the middle.
- **The cube** (type `0xd7`). Its slot shows the first picture of the unfolding cube, unlit (`0x41bf87`); in the middle it lies unfolded, picture 29, with the weapon at its own height (`0x41c301`).

Known difference: some faces are darker than in the original, because the engine works the normals out of the faces (`exploration/bauen.md`, "Licht").

## What the view shows by mission number

The two weather flags are cleared at the start of a mission (`0x410f61`, `0x410f66`), then the setup function may set one. Their only other references in `rr_soft.exe` are the loaders of `adjust.ini` (`0x4f2540`, `0x4f2d70`), and `rr_dx5.exe` sets them in the same missions.

| | Red Star | Terraflux | Source |
|---|---|---|---|
| Rain, `enable_rain` (`0xd1db0c`) | 5 (`0x4f8910`) | 8 (`0x508cc0`) | `rr_dx5.exe` `0x4fc3b0`, `0x50c760` |
| Snow, `enable_snow` (`0xd1dde0`) | 14 (`0x4ffef0`) | 10 (`0x50ac70`) | `rr_dx5.exe` `0x503a41`, `0x50e774` |
| Cut map | 16 | 16 | `0x40c350`, by the name of the map |
| Glows of the alien switches | 16 | 16 | one setup function, `0x5166b0` |

`rr_soft.exe` draws neither rain nor snow, only the 3D versions do (`exploration/missionen.md`). The engine draws both.

**Start of mission 1 against the original** (`tools/oracle/scenarios/terraflux-start.txt`, test `terraflux_view_shows_the_own_side`): the camera arrives at the base of player 1, the funds shown are 2350, as in the original. At the shot the memory of the original holds 1600 and 2350 for players 0 and 1, and 1 as the number of the human. At the same picture count 1.7 % of the pixels differ, nearly all of them single pixels at the edges of the vortex and the diamond; without these two and the blinking "TIP" it is 0.32 %.

## Between the missions

The engine code for the room, the shop, the debriefing and the music is one for both sides. The original asks for the side (`0xbccc20`) only where this section says so.

**Talks.** The side picks the scripts (`0x4cd0bf`, `0x4ccc1d`), the pictures `briefing/b/` and the camera file `lev-b-<n>.seq` (`0x4d13b0`), and the names, texts 310 to 314 (`0x4d333f`). All labels the talks reach before the 16 missions are there (test `terraflux_talks_are_complete`). What the scripts of Terraflux do differently:

- The representative says "Ok." to the start of a mission. Her other line, `play_level1`, is never heard: it wants `REPRESENTATIVE_LIKES_ME` (`0xbccc58`), which is set only by an answer in the first talk of Red Star (`0x4cb20b`), and the choice of a side clears it (`0x4e4b7f`). The same flag chooses between `pres_ending` and `pres_ending2` (`0x4d0659`).
- The advisor has no tip for the missions 8 to 15, his talk closes at once.
- The spy has words for a player without the money (`spy_no_money`).
- Mission 16 has no camera file and no preview, on either side.

**The professor's shop: the same as Red Star.** The list of boosters (`0x4c8c4b`), that of the upgrades (`0x4c8ed0`), the prices (`0x4cb054`, `0x4cb0b4`, `0x4cb0f4`) and the slot machine (`0x4f0fe0`) never read the side. Camouflage is sold from mission 15 on (`0x4c8d7a`), and both sides begin with 2 500 000 and the same six boosters on offer (`0x4e4b60`). Only the script differs: before the missions 12 and 16 the professor of Terraflux turns the player away and sells nothing. Test `shop_sells_the_same_to_terraflux`.

**Debriefing: the same as Red Star** (`0x4d39a0`), for the number of the human and the records of side b:

- Built (`0x47820a`, `0x478ab3`), lost (`0x4400a4`), shots, lives and kills are counted for the human (`0xa7dac8`), so for player 1. All others together are the enemy.
- The records lie at side * 16 + mission (`0x4d39fa`), read from the lines `side b` of `hiscores.dat`.
- The energy is the stage of the base of player 1 (`0x4d3ac5`), and 0 without a base. So the missions 11 and 12 pay 1 000 000 for it: their record is 0 as well. The engine counted 3 there and paid 3 000 000.
- A time equal to the record pays nothing on either side (`0x4d3a23`), equal efficiency or energy pays 1 000 000.

Checked with the original in `tools/oracle/scenarios/terraflux-report.txt`: with the record set to the time of the run and the base taken away it pays nothing for the time and 1 000 000 for energy 0. Test `terraflux_report_is_that_of_player_1`.

**Music: the same as Red Star.** `0x4e8740` gets the kind of screen and the mission, not the side: track 2 in the room, 3 + (mission - 1) mod 7 at the start of a mission (`exploration/ton.md`). Test `sound_track_of_every_screen_and_mission`.

## The missions

Each section holds what the setup function does besides the table. Rules, the computer and the goals are added with the mission. Cells are (x, y).

### Mission 1

- **Setup** (`0x5015b0`): alien defense bonus on (9, 2). The eight robots of player 0 come from the `.ir`: Homing Missile on the 2-Legs of Red Star, no booster.
- **Map:** they stand in a pen, x 15 to 23 and y 9 to 15. Its only way out is a passage one cell wide, from (19, 17) down to (19, 25). There is no base of the computer, so it builds nothing.
- **The computer** (`0x5014a0`) looks at each of its robots that has no attack order, whenever it thinks ([mission 2](#mission-2) has when; the engine still thinks every third tick here):
  - It goes for the nearest enemy it sees, but never for one that carries an Eraser (`0x440720`, head 10). Its head still fires at an Eraser by itself.
  - Without such an enemy it walks back to the cell it appeared on, which every robot keeps from its start (`0x47bbc0`, `+0x444`). One still under way walks to its end first.
  - None of them calls the others, unlike Red Star 1.
  - The order holds until the enemy is gone, out of sight too: whoever has seen the bait follows it across the map.
- **Lost** with the second robot of the human lost (`0x47b980`), Red Star 1 with the third. Won and lost otherwise as everywhere (`0x479a20`).
- **Compared with the original** (`tools/oracle/scenarios/terraflux1.txt`, every robot traced):
  - A Laser sent to (19, 17) draws all eight out. Once it is gone each walks back to its own cell and stands there again.
  - An Eraser on the same way was shot from 500 to 38 energy and stood on (19, 17), and none of the eight took a step.
  - The view at the start and the one of the pen (`terraflux_1_draws_its_views`, the same picture number): 1.7 % and 1.6 % of the pixels are more than 24 levels off, in the vortex and in the ground. Both renderers give the same picture.
  - The end with the second robot lost is read, not seen in the original.
- **Autopilot** (`app/pilot/terraflux_1.cpp`): seven Erasers west of the passage shoot through its wall and hit what walks. A Laser takes the defense bonus, shows itself on (19, 17) and runs.

### Mission 2

- **Setup** (`0x502130`): nothing besides the table.
- **Map:** 41 x 41 cells, no robots. The base of the computer stands on (19, 2), that of the human on (19, 37).
- **Turns:** the game runs in turns of five ticks (`0x479500`). At the end of each (`0x479a20`) every computer counts, and on every third one it orders its last choice and runs the code of the mission (`0x47baf0`, `computer_ai_every`). After that the turn draws one random number (`0x478d94`). Measured on the running original: one draw in 8 pictures, a think every 24. It decides what is built: the lowest bit of the random numbers changes with every draw, so without it the choice below would always fall on the same weapon.
- **What the computer builds** (`0x501630`, `ai_b2.cpp`): as soon as the last choice is paid and it has fewer than eight robots, built and ordered together, it draws the next one: Chain Gun or Homing Missile, half and half, on the 2-Legs of Red Star, with one of the boosters 0 to 3 (speed, turn, power, range).
- **Orders** go to robots that stand, the newest first. A rectangle means a cell drawn in it.
- **Chain Guns** come down the left edge of the map, which is the right of the screen:
  - From (5, 1) to (40, 6) into the corner (1, 1) to (4, 4). They wait there until three robots of the computer stand in it.
  - Then, and from anywhere on (1, 5) to (4, 34), to (1, 35) to (4, 38).
  - From (1, 35) to (10, 38), and from every other place unless they attack the base already, to (11, 35) to (13, 38).
- **Homing Missiles** take two lanes through the middle, up to column 18 the left one:

  | | Left | Right |
  |---|---|---|
  | First post | (11, 16) | (27, 16) |
  | Second post | (11, 25) | (27, 25) |
  | End of the lane | (10, 32) | (28, 32) |
  | Attack from | (10, 32) to (18, 32) | (20, 32) to (27, 32) |

  - One in (1, 1) to (40, 15) goes to the first post if nobody stands there or is on the way.
  - With somebody on the first post the next one goes to the second, if that is free in the same way.
  - Once the second post is taken, the one on the first walks to the end of the lane, and so does each that stands in the last seven cells of it: on to the row it attacks from.
  - A think ends with the first Homing Missile that gets an order or stands in that row, so the older robots wait for the next one.
- **Attack:** whoever enters (11, 35) to (13, 38), under way or not, goes for the base of the human.
- Once the base of the human is gone all go for whom they see, as in Red Star 2.
- **Won** when the base of the computer is gone, whatever robots it has left (`0x47b980`). It is asked before anything else, so it also wins in the tick the human loses the last robot.
- **Compared with the original** (`tools/oracle/scenarios/terraflux2.txt`, every robot traced for 15000 pictures with nobody playing):
  - Chain Guns stood in the corner, on (1 to 4, 34 to 38) and on (11 to 14, 35 to 38), Homing Missiles on both posts of both lanes, on (28, 32), on row 32 and by the base of the human. In the engine they take the same places.
  - The first eight robots alternate in both, Chain Gun first, as their ways show. The lanes differ, the first Homing Missile takes the right one in the original and the left one here: the cell a robot appears on is drawn too, and other parts of the game draw in between.
  - The view at the start and that of the first post with a Homing Missile on it (`terraflux_2_draws_its_views`): 2.0 % and 3.1 % of the pixels are more than 24 levels off, in the vortex and in the ground. The second one is picture 7993 of the original and 4409 of the engine, where the post is taken earlier, with the waves in the same phase. Both renderers give the same picture.
  - The original shows no tip "Robos bauen mit Space-Taste" at the start of this mission, which came after another one in the same run. The engine shows it in every mission.
  - The end with the base of the computer is read, not seen in the original.
- **Autopilot** (`save_after_terraflux_2`): Pulse Guns on 2-Legs whenever the funds reach. Each shoots at what comes within 700, else it goes for the base. Won at the first try after 5:27, 13 of 21 robots lost, yellow base.

### Mission 3

- **Setup** (`0x502850`): the robots on the cells (0, 0) to (9, 9) and (40, 40) to (49, 49) get the alien weapon bonus (`0x47b6b0`, the byte at +0x48a).
- **Map:** 46 x 46 cells. The base of the human stands on (21, 26), on an island behind walls. A dry bridge leads to it from the north, in the south one lies under water: 4-Legs wade over it, 2-Legs do not. The computer has no base and builds nothing.
- **The computer** has 44 robots, Chain Guns and Rocket Launchers on the 2-Legs and 4-Legs of Red Star, in eight hangars of ten by ten cells along the edge. They come in six waves (`0x5021a0`):

  | Wave | Hangar from | Robots |
  |---|---|---|
  | 1 | (20, 0) | 6 |
  | 2 | (20, 40) | 6 |
  | 3 | (40, 20) | 6 |
  | 4 | (0, 20) | 6 |
  | 5 | (40, 0) and (0, 40) | 12 |
  | 6 | (0, 0) and (40, 40), with the weapon bonus | 8 |

- **When a wave goes** (`0x502700`, at every think, see [mission 2](#mission-2)): the first at the 11th think. Each further one at the 31st think with at most one robot of the waves sent before left (a counter at `0xd281f4`, the number of the next wave at `0xd281f0`). Until then the robots in the hangars get no order, they stand and shoot at what they see.
- **Where it goes:** each robot gets the order to attack the cell of the human's base (`0x440260`) and gets it again whenever it is not at it. The code that sends them asks for no player: a robot of the human in the hangar gets the order too, and attacks its own base (read, not seen in the original).
- Once the base of the human is gone all go for whom they see.
- **Lost** with the base of the human, whatever robots are left (`0x47b980`). This is the object of the walkthrough. Won with the last robot of the computer.
- **How they walk.** Two things all robots of the original do, but the engine only here so far:
  - The cell of a base is taken, so a robot goes to a free one on the smallest ring around it that has one it can reach. Of these it takes the one with the fewest steps along the axes to its own cell (`0x449940` hands that one to `0x4490fc`). The engine measured from the goal, and does so in Red Star and in Terraflux 1 and 2.
  - The order to attack a base does not look for the way once more after a second, an order to walk does (states 9 and 1 in `0x439f80`).
  - Known difference: the original asks only once in up to 60 ticks whether the base is in range and in sight (state 9), the engine at every tick. So its robots stop a little earlier. From mission 4 on the engine asks as the original does.
- **Compared with the original** (`tools/oracle/scenarios/terraflux3.txt`, every robot traced):
  - All cells of the map have the same walk flags, and the first ways of the four newest robots of the first wave are the same cell by cell.
  - Four of the six walk down the bridge as in the original, 5 ticks later. The fifth takes the left lane of the bridge, in the original the right one, and the last is nearly one cell further back.
  - The second wave went 31 thinks after five of the first were taken off the count. The waves after it are read, not seen.
  - With the base taken away and a robot left the original says "Mission fehlgeschlagen".
  - The view at the start and that of the first wave on the bridge (`terraflux_3_draws_its_views`, the same picture number): 6.8 % and 14.0 % of the pixels are more than 24 levels off. Nearly all of it is the ground under the water, which moves by chance in every picture (`exploration/grafik.md`), and the robots that are those 5 ticks behind. Both renderers give the same picture.
- **Autopilot** (`app/pilot/terraflux_3.cpp`): six Pulse Guns on 2-Legs behind the north gate. Once the hangar in the east is empty three of them walk round the map to the south shore, from where they reach what stands in the water and shoots over the wall. Won after 8:08, no robot lost, yellow base.

### Mission 4

The base of the computer lies in a walled yard. Its gate has the door cell (18, 8) and one switch at (24, 17), in the only gap of the long wall between the bases. Kangaroos hop over the pipes in the west, the others cannot leave while the gate is shut. The human has no robots at the start and builds from Laser, Pulse Gun and Buzzer on 2-Legs or Spider.

- **Setup** (`0x503090`): alien weapon bonus on (35, 4) and (9, 17).
- **What the computer builds** (`0x502910`, `ai_b4.cpp`): while it has fewer than seven robots, built and ordered together. The head is a Rocket Launcher or a Homing Missile by chance. A booster comes with two in ten, always the speed booster. The legs are 2-Legs, 4-Legs or Kangaroo, each as likely.
- **All but the kangaroos** go through three modes:
  - Mode 0: a robot that stands gets the order to walk to (22, 12), but not while it is in the yard, (8, 6) to (17, 10), and the door cell is taken. So they wait in the yard until somebody holds the switch. In (21, 10) to (24, 14) mode 1 begins.
  - Mode 1: it attacks the base of the human. If it sees an enemy, mode 2 begins and it gets the order to attack it, but the order for the base follows in the same think and wins. So it turns to the enemy one think later.
  - Mode 2: it attacks the enemy it was sent against as long as it sees it, else the nearest one it sees. With nobody in sight it goes back to mode 1 and to the base.
- **Kangaroos** go to a cell drawn in (0, 13) to (2, 15), then to one in (2, 29) to (4, 31). On both ways they attack the nearest enemy they see. From there they attack the base of the human and look after nobody.
- **Once the base of the human is gone** the kangaroos attack the nearest enemy anywhere on the map (`0x4486c0`). The others end their way and guard the cell they were on (`0x4401d0`, state 7 in `0x439f80`).
- **Shooting in passing** (state 9 in `0x439f80`): a robot on its way to a base asks only once in 1 to 60 ticks whether the base is in range and in sight. Then it also picks the nearest enemy and shoots at it without stopping. All robots of the original do that. The engine does it from Terraflux 4 on, the missions built before were compared and are won without it.
- **Won and lost** as usual, `0x47b980` has no rule for this mission.
- The setup also writes 600 to `0xc234b0` and 450 to `0xc234b4`, as in mission 1. `assumption:` they do not matter for the rules, what reads them is not known.
- **Compared with the original** (`tools/oracle/scenarios/terraflux4.txt`, every robot traced, the random number set to 0 before the mission as in the engine):
  - The first robot has the same parts and waits on the same cell. The second waits on another cell of the yard, and from the third on the order of the parts differs, because the original draws a different number of times in between (not looked into).
  - The robots wait in the yard, by twos and threes beside the base, for as long as the switch is free. Six pictures after a Laser has stepped on it all start for (22, 12), and then go for the Laser.
  - The kangaroos come down the left edge over (1, 14) and (3, 29) and stop west of the base of the human.
  - With the base of the human taken away the two kangaroos and those in the middle of a fight have the attack order (state 6), the others guard (state 7).
  - The view at the start and that of the yard (`terraflux_4_draws_its_views`, the same picture numbers 653 and 2610): 2.5 % and 2.8 % of the pixels are more than 24 levels off. At the start that is the vortex and the tip at the lower edge, which the original does not show there. In the yard it is the second robot. Both renderers give the same picture.
- **Autopilot** (`app/pilot/terraflux_4.cpp`): it buys the fire frequency booster, more base energy and the regeneration of the base from the professor. Two Pulse Guns at home take the kangaroos. Four more stand before the gate, one of them with the weapon bonus of (9, 17), which makes its shot a fan. Then a Laser steps on the switch, and they shoot whoever comes out one by one. With one left at most they go in for the base. Each stage of it takes all of them along with its wave, so they come three times. Won at the first try after 17:24, 30 robots lost, yellow base. With this shopping list three of three start times are won.

### Mission 5

The computer has two bases, that of player 0 at (3, 3) and that of player 2 at (34, 19). The human starts at (8, 37). Nobody has robots at the start. The human builds from Laser, Pulse Gun, Buzzer and Nitrogrenade on 2-Legs, Teleporter or Spider.

- **Wind** (setup `0x506240`, tick `0x503170`): three areas of cells move every robot on them, whoever it belongs to: (14, 23) to (19, 24) towards -y, (13, 18) to (14, 23) towards +x, (8, 18) to (9, 23) towards -x. It is `b5_wind_speed` of `adjust.ini`, 3.04 a tick, and neither walls nor robots are asked. It comes after the robots' own ticks (`0x478720`, then `0x419f80`), the area laid last first. An area is gone through cell by cell in rows, so a robot blown into the next cell of its row is moved a second time in that tick.
- **Walking in wind** (`0x44b45d`): on a cell of the areas (bit `0x4000000`) a step of a walker is done as soon as the robot is on the cell it goes to, without reaching its middle. The last cell of the way still has to be reached.
- **What base 2 builds belongs to player 0** from the start (`0x47bdb0`), the robot only remembers the base. The wave of base 2 counts as one of player 0 (`0x47bd20`), and so do the funds of a robot destroyed (`0x47bcf0`).
- **What the computer builds** (`0x503260`, `ai_b5.cpp`). Its robots go rounds, and each round has one robot. Everything is on 4-Legs. The first base builds a Magneton with the range booster while it has fewer of them, built and ordered, than Magneton rounds are empty, else a Rocket Launcher by the same rule. A Rocket Launcher has the speed booster or none, half and half. The second base builds Rocket Launchers only.
- An oddity: the code of the second base looks for the robots on its rounds among those of player 2, who never has any. So it always finds three empty rounds and keeps three Rocket Launchers, also when they have left their round.
- **The rounds**, given to a new robot in this order, newest robot first. Who finds none empty stands where it is.

| Mode in the exe | Base | Head | Cells |
|---|---|---|---|
| 10000 | 0 | Magneton | (1, 6), (3, 6), (1, 6), (1, 1) |
| 11000 | 0 | Magneton | (4, 6), (6, 6) |
| 12000 | 0 | Magneton | (10, 6), (12, 6) |
| 1000 | 0 | Rocket Launcher | (7, 5), (19, 4), (34, 4), (35, 15), (34, 4), (19, 4) |
| 2000 | 2 | Rocket Launcher | (34, 22), (33, 34), (21, 35), (22, 27), (21, 21), (22, 27), (21, 35), (33, 34) |
| 3000 | 2 | Rocket Launcher | (31, 18), (22, 18), (19, 16), (6, 16), then a fork, (19, 16), (22, 18) |
| 4000 | 2 | Rocket Launcher | (6, 17), (20, 17), (20, 20), (31, 20), then a fork, (20, 20), (20, 17) |
| 5000 | 0 | Rocket Launcher | (21, 15), (21, 7) |
| 7000, 7100, 7200 | 0 | Rocket Launcher | guards on (5, 3), (5, 2), (5, 1) |

- **On its way** a robot attacks the enemy it was sent against as long as it sees it, else the nearest one it sees (`0x442350`), and goes on once it sees nobody.
- **The forks:** with one chance in two the robot leaves its round, which is then empty. From 3000 it goes to (3, 25), from 4000 over (19, 16) and (6, 16) to (3, 25). There every second one makes a detour to (12, 25).
- **The guards** end their way on their cell (`0x4401d0`). If the human has a robot in (0, 0) to (50, 6) at that moment (`0x47b8f0`), they stay for good, eight times in ten. Else they leave over (13, 17), (19, 16) and (6, 16) to (3, 25) as the others do, so without a visitor they are the first attackers.
- **The storm** (mode 6003): the robot attacks the base of the human, turns to the nearest enemy it sees and goes back to the base once it sees nobody.
- **Once the base of the human is gone** all robots attack the nearest enemy anywhere on the map (`0x4486c0`), and nothing more is built.
- The function has more modes, 8000 to 8004, 9000 to 9002, 9100 to 9102, 20002 and 20003. Nothing leads to them, they are not built.
- **Won and lost** as usual, `0x47b980` has no rule for this mission: both bases and all robots of the computer have to go.
- **The wave of a base is not halved here.** The constructor of the wave (`0x49e654`) halves its radius for the mission variable 5 and 7, which counts from 0: these are missions 6 and 8.
- The setup also writes 600 to `0xc234b0` and 450 to `0xc234b4`, as in missions 1 and 4.
- **The lanes end in acid** on the side the wind blows to. A Laser on 2-Legs that walks from (13, 26) up the lane at (13, 23) to (13, 18) is blown into it, with the speed booster it gets through.
- **Compared with the original** (`tools/oracle/scenarios/terraflux5.txt`, every robot traced, the random number set to 0 before the mission as in the engine):
  - Both bases build in the same beat: the robots of base 2 appear at pictures 858, 1675 and 2493 (engine 864, 1680, 2496), those of base 0 at 1002, 1963, 2925, 3743, 4561, 5377, 6195 and 7013 (engine 1008, 1968, 2928, 3744, 4560, 5376, 6192, 7008).
  - Every round has the cells and the order of the table, and the ways between them take the same time within 6 % while nobody is in the way. The guards leave over (13, 17), (19, 16), (6, 16) and (3, 25) and storm. Which robot turns off at a fork is chance and differs, and so does the free cell beside the base where a robot appears.
  - The wind on a Laser walking up the lane from (13, 26): it goes the same way, at most 10 units (a cell has 200) apart, is blown to (15, 22) and loses 84 energy in 12 ticks in the acid, in both.
  - The view at the start and that of the second base (`terraflux_5_draws_its_views`, the same picture numbers 653 and 2610): 2.0 % and 5.3 % of the pixels are more than 24 levels off. At the start that is the vortex and the tip at the lower edge, which the original does not show there. At the second base it is the water, which moves by chance, and the robot that stands on another cell. Both renderers give the same picture.
- **Autopilot** (`app/pilot/terraflux_5.cpp`): it buys the speed booster and a shorter production time from the professor. It builds only Pulse Guns on 2-Legs with the speed booster, which the wind does not get into the acid. Five at a time go for the second base, then for the first one, and pass by who is not right beside them. Each stage of a base takes them along with its wave, so they come again until all is gone. Won at the first try after 19:48, 43 robots lost. With this shopping list six of six start times are won.

### Mission 6

The base of the computer (player 0) is at (2, 2), that of the human at (42, 42), each with one stage (setup `0x507230`). The human builds from Laser, Pulse Gun and Buzzer on 2-Legs, Teleporter, Spider or Jet-Car. The funds of 550 pay for two robots at most.

- **Robots at the start**, all of player 0 on 2-Legs, with the mode the setup gives them:

| Mode | Head | Booster | Cell | What it does (`0x5064f0`) |
|---|---|---|---|---|
| 100, 200, 300 | Rocket Launcher | speed | (34, 39), (34, 42), (34, 38) | walk to (40, 39), (38, 42) and (43, 38) and attack the base of the human from there |
| 400 | Rocket Launcher | speed | (16, 39) | round (16, 39), (16, 30), (20, 30), (20, 39), (20, 30), (16, 30) |
| 500 | Rocket Launcher | speed | (36, 23) | round (36, 23), (40, 23), (40, 26), (36, 26) |
| 600, 602 | Magneton | range | (1, 27), (7, 43) | round (1, 27), (7, 27), (7, 43), (1, 43), the second one from its third cell on |
| 700 | Chain Gun | speed | (8, 19), (5, 19), (5, 24), (8, 24) | the ambush |

- **Nobody turns to an enemy it sees.** The robots on their rounds only shoot from where they walk, the three attackers not even that: they aim at the base alone. At the end of a round one think passes before it starts again.
- **The base of the human falls** to the three attackers in 26 seconds if nobody is in their way, and its wave takes them along. The code has them shoot on at the place of the base (states 10 and 11 of `0x439f80` do not ask whether it stands). The engine ends the attack there, because nobody of them is left to do it.
- **The ambush:** the four end their way (`0x4401d0`) and wait until the oldest robot of the human stands on (20, 10) when the computer thinks. Then all four attack that robot, wherever it is and whether they see it or not. When it falls they go for the next oldest one. A younger robot may walk over the cell.
- **What the computer builds:** a Rocket Launcher on 2-Legs with the speed booster while it has fewer than four of them, built and ordered. A new one takes the first free post of (5, 1), (5, 3), (5, 5) and (3, 4) and stays there.
- **Rail cars** at (6, 10), (28, 37) and (37, 2), one on each of three closed tracks, with the speed `taran_speed` (0.1 pieces of track, 80 units a tick). A car starts in the middle of the first piece of track whose rectangle between its two ends, one cell wider on each side, holds the cell (`0x4ede50`). It destroys every robot within 150 (`0x4ee0a0`). There are no switches here. The code also has it do 100000 damage to a base within 50, no track comes that near one.
- **The waves:** the wave of a lost stage reaches half as far (`0x49e654`), and one that is not of the human does half the damage (`0x49e870`).
- Alien bonuses: speed on (26, 34), weapon on (11, 15), defense on (42, 2).
- **Won and lost** as usual, `0x47b980` has no rule for this mission. Without a base the human plays on while a robot is left.
- The setup also writes 600 to `0xc234b0` and 450 to `0xc234b4`, as in missions 1, 4 and 5.
- **Compared with the original** (`tools/oracle/scenarios/terraflux6.txt`, every robot traced, the random number set to 0 before the mission as in the engine; a picture of the original is 5/8 of a tick):
  - The four robots on their rounds are at most 24 units (a cell has 200) from those of the engine at the same picture, over 7600 pictures.
  - The four Rocket Launchers appear at pictures 719, 1393, 2067 and 2741 (engine 720, 1392, 2066 and 2738) and take the posts in the order above.
  - The wave of the base of the human takes 119 energy from the attackers at each ring, in both.
  - The ambush, with a Laser put on (20, 10) at picture 1453: all four leave for it at picture 1505 (engine 1506), without seeing it. The first one stays within 15 units of the engine's over the next 600 pictures. The others take the same way, but queue up in the narrow lane in another order, up to four and a half cells apart.
  - The view at the start and that of the ambush with the acid (`terraflux_6_draws_its_views`, pictures 653 and 1336): 6.5 % and 1.4 % of the pixels are more than 24 levels off. At the start that is the vortex, the fire and sparks of the rockets on the base, and the tip at the lower edge, which the original does not show there. Both renderers give the same picture.
- **Autopilot** (`app/pilot/terraflux_6.cpp`): it buys the range booster and builds two Lasers with it. They reach 12 cells, a Rocket Launcher 7, a Chain Gun 6 and a Magneton with its booster 3.5. As nobody comes for them, they walk from one place out of reach to the next and shoot from there: the western Rocket Launcher, the eastern one, the Magnetons, the ambush, the base from (13, 3), and at last the guards at their posts. The way north leads over the rails at (34, 32) and (34, 29); they cross right after the car. Won at the first try after 38:37, no robot lost. Nine of nine start times are won.

### Mission 8

- **Setup** (`rr_soft.exe 0x508cc0`): offers Eraser, Buzzer and Disrupter, and Spider and Jet-Car. Funds for players 0 to 3 are 9999, 2000, 3000 and 3000 (the offers and funds are also recorded in the table at `0x52f4f0`). Places three Oiler robots of player 0 on 4-Tires with speed boosters at (28, 11), (28, 12) and (28, 13), sets each patrol state to 7, and enables rain. The map's `b-08.ir` contains `0`, so the setup adds the only three starting robots. An alien weapon bonus is at (17, 15).
- **The computer** (`rr_soft.exe 0x507ea0`): counts existing and ordered robots by patrol role and caps its patrol population at 15. States 100, 200, 300, 400, 500, 600, 650, 700, 800 and 900 send their robots to (1,12), (7,12), (16,15), (18,15), (16,16), (18,16), (21,5), (20,8), (17,4) and (26,7). States 1100, 1200, 1300, 1400 and 1500 send a convoy through (28,9) to (28,13); the following states wait on switch bits at `0x8a314c`, `0x8a394c`, `0x8a414c` and `0x8a494c`. State 2000 sends its robot to the human base.
- **Not checked:** the complete build composition and switch timings in a live original run, the view comparison, and a campaign autopilot win. The walkthrough in `spielwissen.md` describes Homing Missiles on 4-Tires, two attackers, and one alien weapon bonus; these hints are not treated as executable rules.

### Mission 7

The base of the computer (player 0) is at (22, 20), that of the human at (21, 24), each with three stages (setup `0x507d60`). They lie back to back, but each fort has only one way out: the human's leaves by the north west, the computer's by the south east, so the way from one to the other is about 135 steps long. Nobody has a robot at the start. The human builds from Laser, Pulse Gun, Buzzer, Nitro and Disturber on 2-Legs, Teleporter, Spider or Jet-Car with 3000, the computer has 5000.

- Alien weapon bonus on (2, 2), (42, 1), (16, 27), (24, 27).
- Blocks the cells (21, 21) and (22, 23) with the bits `0x800001`.
- **What the computer builds** (`0x5075a0`, only for player 0): as soon as the last robot is paid it draws the next one, and there is no limit to their number. Drawn in this order, each with a `LogicRand` of its own: the head (Rocket Launcher, Homing Missile or Mine Spreader), the legs (2-Legs, 4-Legs, Kangaroo or Caterpillar) and the booster (0 to 7, with speed for the camouflage; 7 is the attack booster).
- **Its robots wait for each other.** While the base of the human stands, each goes through these modes:

| Mode | What the robot does |
|---|---|
| 0 | walks to the area (30, 38) to (38, 41) and turns to nobody |
| 1 | waits there; once three wait, all of them take the same way |
| 10, 20, 30, 40 | walks to (6, 34) to (7, 37), (41, 1) to (42, 2), (2, 40) to (3, 41) or (36, 6) to (37, 7) and attacks whom it sees on the way (`0x442350`) |
| 100 | at the end of its way: attacks the base of the human, turns to the nearest enemy it sees and goes back to the base when it sees none |

- The way is drawn at every think, also while nobody waits for it.
- **Without the base of the human** every robot that attacks nobody goes for the nearest enemy, wherever it is. The computer goes on building.
- **Won and lost** as usual, `0x47b980` has no rule for this mission. The half radius and the halved damage of the waves belong to missions 6 and 8, not to this one.
- **Compared with the original** (`tools/oracle/scenarios/terraflux7.txt`, every robot traced, nobody plays, the random number set to 0 before the mission as in the engine; a picture of the original is 5/8 of a tick):
  - The first ten robots appear at most 14 pictures from those of the engine, over 11500 pictures (original 1147, 2401, 3795, 4759, 6155, engine 1152, 2403, 3798, 4760, 6152 and so on), with the same legs in the same order. The trace does not show head and booster.
  - The cell where a robot appears differs for most of them. The original draws other random numbers in between.
  - The first three set out from the gathering place after picture 7343 and take the way to (6, 34), the next three that to (36, 6), in both.
  - The view at the start and that of the gathering place (`terraflux_7_draws_its_views`, pictures 653 and 7343): 3.5 % and 5.1 % of the pixels are more than 24 levels off. At the start that is the vortex and the tip at the lower edge, which the original does not show there. At the gathering place the same three robots with mines wait in both, on other cells. Both renderers give the same picture.
- **Autopilot** (`app/pilot/terraflux_7.cpp`): Pulse Guns on Jet-Cars with the speed booster, bought before mission 5. The robots of the computer come down the only way to its base one by one, and who stops to fight there never arrives. The cars wait in their own fort until five are together, or three with the weapon bonus among them, and then drive past everybody to a cell beside the base. There all shots of the fan hit: one boosted Pulse Gun takes a stage in 130 to 900 ticks, depending on the cell. The wave of the stage takes every car within 17 cells along, whatever its legs, but a lost robot gives its price back. Won at the first try after 67561 ticks, 103 robots lost. Seven of nine start times are won, a lost try is loaded again up to three times.

### Mission 8

- **Setup** (`rr_soft.exe 0x508cc0`): offers Eraser, Buzzer and Disrupter, plus Spider and Jet-Car. Funds for players 0 to 3 are 9999, 2000, 3000 and 3000. The map has no starting robots (`b-08.ir` contains `0`); setup adds three player 0 Oilers on 4-Tires with speed boosters at (28, 11), (28, 12) and (28, 13), each with patrol state 7. The alien weapon bonus is at (17, 15). Rain is enabled through the same flag as Red Star 5.
- **Computer** (`rr_soft.exe 0x507ea0`): counts queued and existing robots and stops at 15. It fills patrol roles with Homing Missiles on 4-Tires and the attack booster (states 100, 200 and 700), Chain Guns on 2-Legs with speed (300, 400, 500, 600 and 650), and Mine Spreaders on Caterpillars with range (800 and 900). The remaining orders are Oilers on 2-Legs with the power booster. The patrol destinations for states 100 through 900 are (1, 12), (7, 12), (16, 15), (18, 15), (16, 16), (18, 16), (21, 5), (20, 8), (17, 4) and (26, 7). States 101, 301, 801 and 901 select an enemy they see.
- States 1100, 1200, 1300, 1400 and 1500 walk through (28, 9) to (28, 13). At the next state after each cell, the computer waits for the low bit at `0x8a314c`, `0x8a394c`, `0x8a414c` or `0x8a494c` to clear. Once five robots wait after the last switch, they go for the human base in state 2000. If the human base is gone, idle computer robots choose an enemy they see.
- **Base waves** (`rr_soft.exe 0x49e654`, `0x49e870`): a lost base's wave reaches half its usual radius and does half damage. The same rule applies in Terraflux 6.
- **Compared with the original** (`tools/oracle/scenarios/terraflux8.txt`): the start and a later frame were captured with `rr_soft.exe`; the engine picture comparison and switch timing still need to be recorded.
- **Autopilot** (`app/pilot/terraflux_8.cpp`): Erasers on Jet-Cars with speed, one car takes the weapon bonus and the group drives through the tunnels toward the computer base. The campaign test measures whether this plan wins from the saved campaign after mission 7.

### Mission 9

- Alien weapon bonus on (30, 12), (24, 11).
- A rail car at (1, 10) with a speed of its own (0.005), a switch glow at (10, 9).

### Mission 10

- Switches `enable_snow` on (`0xd1dde0`), as Red Star 14 does. `rr_soft.exe` draws no flake there, the 3D versions do.

### Mission 11

- Robots of player 0, Mine Spreader on Caterpillar, speed booster, on (18, 15), (17, 14), (19, 14).
- Robots of player 0, Rocket Launcher on 2-Legs, no booster, on (16, 32), (20, 32).
- Robots of player 0, Rocket Launcher on 2-Legs, speed booster, on (8, 25), (10, 20), (26, 25), (28, 20), (12, 25), (8, 14), (10, 14), (26, 14), (28, 14), (12, 16), (24, 16), (16, 22), (20, 22).

### Mission 12

- Rail cars at (33, 17) and (2, 17), both standing still. Many switch glows and objects of `ai_b12.cpp`, not listed here yet.

### Mission 13

- Alien speed bonus on (37, 26), (20, 30).

### Mission 14

- Robots of player 0, Rocket Launcher on 2-Legs, speed booster, on (2, 29), (27, 34), (21, 31), (24, 38), (22, 41), (19, 43), (18, 46), (28, 40), (30, 43), (30, 46), (30, 46), (32, 28).
- Robots of player 0, Homing Missile on 2-Legs, speed booster, on (6, 35), (14, 32), (5, 23), (17, 13), (26, 15), (46, 23).
- Marks the robots standing on the cells (39, 44) to (43, 47): +0x48a, +0x484 and +0x488 are set to 1.

### Mission 15

- Alien weapon bonus on (3, 40), (3, 42), (3, 44).
- Robots of player 0, Mine Spreader on Caterpillar, no booster, on (14, 9).
- Robots of player 0, Rocket Launcher on Caterpillar, no booster, on (14, 4), (13, 15), (12, 15), (4, 15).
- Robots of player 0, Homing Missile on Caterpillar, no booster, on (7, 16), (6, 12).
- Robots of player 0, Mine Spreader on 2-Legs, no booster, on (8, 12).
- Robots of player 0, Homing Missile on 2-Legs, no booster, on (11, 6).

### Mission 16

- Robots of player 3, Alien on Alien, speed booster, on (66, 3), (68, 12), (76, 12).
- The same function as Red Star 16, on the same map (`b-16` and `a-16` have the same files).
- Until the mission has its rules the engine ends it as won at the first tick, because no enemy is on the map.
