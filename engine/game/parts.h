#pragma once

// The part numbers of the original, the N of [HeadN] and [LegsN] in reflux.ini.
namespace rr {

// Heads (weapons).
constexpr int kChainGun = 0;
constexpr int kRockets = 1;
constexpr int kHoming = 2;  // the heat guided head
constexpr int kMines = 3;
constexpr int kOiler = 4;  // its grenade and the puddles
constexpr int kMagneton = 5;
constexpr int kForceField = 6;  // fires nothing but puts up beams
constexpr int kNukeHead = 7;    // blows itself up with everything around it
constexpr int kLaser = 8;
constexpr int kPulse = 9;    // shoots the pulsar
constexpr int kEraser = 10;  // three projectiles that leave a ribbon each and no smoke
constexpr int kBuzzer = 11;  // a discharge from the head to the spot it was aimed at
constexpr int kNitro = 12;   // the nitrogrenade: it freezes robots and water
constexpr int kDisturberHead = 13;
constexpr int kHolo = 14;      // the whirlwind (PartFile tornado): it takes a robot along and drops it
constexpr int kInfector = 15;  // its two projectiles make a robot ill until it is gone
constexpr int kAlienHead = 16;

// Legs (chassis).
constexpr int kTwoLegsFirepower = 0;
constexpr int kFourLegs = 1;
constexpr int kKangaroo = 2;
constexpr int kCaterpillar = 3;
constexpr int kFourTires = 4;
constexpr int kAmphibian = 5;
constexpr int kPropellerLegs = 6;
constexpr int kSnailLegs = 7;
constexpr int kTwoLegsBrainpower = 8;
constexpr int kTeleporter = 9;
constexpr int kJetPack = 10;  // flies over low obstacles on a flame
constexpr int kSpider = 11;
constexpr int kJetCar = 12;
constexpr int kHovercraft = 13;
constexpr int kAntigravLegs = 14;
constexpr int kCubeLegs = 15;  // rolls as a cube and unfolds where it stands (type 0xd7)
constexpr int kAlienLegs = 16;

}  // namespace rr
