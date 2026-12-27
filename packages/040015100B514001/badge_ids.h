#pragma once
// Written by scripts/game_tables.py from the game's BadgeInfoParam, in the order of the checklist in panel.json. Do not edit.
static const struct { int id; const char *icon; } badges[]={
    {35,"ExActParachuteCap"},   // Parachute Cap
    {34,"ExActWallClimbJump"},   // Wall-Climb Jump
    {29,"ExActGoodSwimmer"},   // Dolphin Kick
    {39,"ExActSquatHighJump"},   // Crouching High Jump
    {0,"Luigi"},   // Floating High Jump
    {53,"ExActWireCap"},   // Grappling Vine
    {14,"ExActDrone"},   // Boosting Spin Jump
    {42,"ExActTwoStepJump"},   // Timed High Jump
    {8,"ExActPDash"},   // Fast Dash
    {9,"ExActStampGetCoin"},   // Coin Reward
    {28,"ExActDottedLineBlock"},   // Add ! Blocks
    {46,"ExActRestartSuper"},   // Auto Super Mushroom
    {47,"ExActRhythmJump"},   // Rhythm Jump
    {49,"ExActReturnJump"},   // Safety Bounce
    {32,"ExActCompass"},   // Sensor
    {40,"ExActCoinSuction"},   // Coin Magnet
    {55,"ExActForceItemGetElephant"},   // All Elephant Power
    {54,"ExActForceItemGetFire"},   // All Fire Power
    {58,"ExActForceItemGetBubble"},   // All Bubble Power
    {57,"ExActForceItemGetDrill"},   // All Drill Power
#ifndef SWITCH_TITLE
    {21,NULL},   // All Flower Power. Its icon is in the add-on data, which modules cannot read.
#endif
    {19,"HoverBoots"},   // Jet Run
    {4,"ExActSpring"},   // Spring Feet
    {38,"ExActInvisible"},   // Invisibility
    {33,"ExActHumming"},   // Sound Off?
};
