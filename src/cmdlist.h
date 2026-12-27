// Command list data (MK1 arcade). Input syntax: tokens separated by spaces:
//   F B U D = directions (towards / away from the opponent, up, down); LP HP LK HK BL = buttons; + = simultaneous;
//   {TEXT} = small note (use _ for spaces). Source: MKKomplete (icemantraveler.github.io/mkksg, arcade version) and MK Nexus;
// the seven fatalities were checked in the game.
// Order = the character select grid (same as Color Edit).
#pragma once
struct CmdMove { const char *name, *input, *dist; };
struct CmdFighter { const char *name; const CmdMove *special; int nspecial; const CmdMove *finish; int nfinish; };

#define CM(a) a, (int)(sizeof(a) / sizeof(a[0]))
static const CmdMove CM_CAGE_S[] = {{"Green Bolt", "B F LP", ""}, {"Shadow Kick", "B F LK", ""}, {"Split Punch", "LP + BL", "CLOSE"}};
static const CmdMove CM_CAGE_F[] = {{"Fatality: Decap Uppercut", "F F F HP", "CLOSE"}};
static const CmdMove CM_KANO_S[] = {{"Knife Throw", "{HOLD} BL B F", ""}, {"Cannonball", "{HOLD} BL F D B U F {RELEASE}", "HOLD BL TO HOVER"}};
static const CmdMove CM_KANO_F[] = {{"Fatality: Heart Rip", "B D F LP", "CLOSE"}};
static const CmdMove CM_SUB_S[] = {{"Freeze", "D F LP", ""}, {"Slide", "B + LP + LK + BL", ""}};
static const CmdMove CM_SUB_F[] = {{"Fatality: Spine Rip", "F D F HP", "CLOSE"}};
static const CmdMove CM_SON_S[] = {{"Energy Rings", "LP B LP", ""}, {"Square Wave Punch", "F B HP", ""}, {"Leg Grab", "D + LP + LK + BL", "CLOSE"}};
static const CmdMove CM_SON_F[] = {{"Fatality: Flame Kiss", "F F B B BL", "ANYWHERE"}};
static const CmdMove CM_RAI_S[] = {{"Lightning Bolt", "D F LP", ""}, {"Torpedo", "B B F", ""}, {"Teleport", "D U", ""}};
static const CmdMove CM_RAI_F[] = {{"Fatality: Electro-Decap", "F B B B HP", "CLOSE"}};
static const CmdMove CM_LIU_S[] = {{"Fireball", "F F HP", ""}, {"Flying Kick", "F F HK", ""}};
static const CmdMove CM_LIU_F[] = {{"Fatality: Deadly Uppercut", "{HOLD} BL D B U F D {RELEASE}", "ANYWHERE"}};
static const CmdMove CM_SCO_S[] = {{"Spear", "B B LP", ""}, {"Teleport Punch", "D B HP", ""}};
static const CmdMove CM_SCO_F[] = {{"Fatality: Toasty!", "{HOLD} BL U U", "SWEEP"}};
static const CmdFighter CMD_FIGHTERS[7] = {
    {"JOHNNY CAGE", CM(CM_CAGE_S), CM(CM_CAGE_F)}, {"KANO", CM(CM_KANO_S), CM(CM_KANO_F)}, {"SUB-ZERO", CM(CM_SUB_S), CM(CM_SUB_F)},
    {"SONYA", CM(CM_SON_S), CM(CM_SON_F)}, {"RAIDEN", CM(CM_RAI_S), CM(CM_RAI_F)}, {"LIU KANG", CM(CM_LIU_S), CM(CM_LIU_F)}, {"SCORPION", CM(CM_SCO_S), CM(CM_SCO_F)}};
// Arcade fighter id -> index in CMD_FIGHTERS
static const int CMD_FROM_ID[7] = {0, 1, 4, 5, 6, 2, 3};
