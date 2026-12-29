/****************************************************************************
 * gameprofile.cpp
 *
 * See gameprofile.h.
 ***************************************************************************/
#include <algorithm>

#include "fceugx.h"
#include "bundle.h"
#include "preferences.h"
#include "playerseats.h"
#include "gameprofile.h"
#include "gamedb.h"
#include "fceultra/types.h"
#include "fceultra/git.h"
#include "fceultra/fceu.h"

extern int eoptions; // fceugx.cpp

static GameProfile profile;
static bool overridden = false;
static int bundleController = -1; //!< what a bundle's settings chose for its one game

//!What the database knows, and what the core worked out from the NES 2.0 header or its own table
static GameProfile Lookup(uint32_t crc)
{
	const GameDbRecord record = GameDbLookup(crc);
	GameProfile game;
	game.players = record.players;

	const bool coreZapper = GameInfo && (GameInfo->input[0] == SI_ZAPPER || GameInfo->input[1] == SI_ZAPPER);

	if(record.device == GameDevice::Zapper || coreZapper)
	{
		game.controller = CTRL_ZAPPER;
	}
	// by the list or the header, never the player count: many 3+ player games pass one pad around
	else if(record.padPorts == 4 || (eoptions & NES20_FOURSCORE))
	{
		game.controller = CTRL_PAD4;
		game.multitap = true;
	}
	return game;
}

void GameProfile_Load(uint32_t crc)
{
	// a bundle's settings say what its one game uses: keep that before it is changed
	if(Bundle_Active() && bundleController < 0)
		bundleController = EmuSettings.controller;

	profile = Lookup(crc);
	PlayerSeats::Reset();
	GameProfile_UseDetected();
}

int GameProfile_DetectedController()
{
	if(profile.controller >= 0)
		return profile.controller;
	return bundleController >= 0 ? bundleController : CTRL_PAD2;
}

void GameProfile_SetController(int ctrl)
{
	EmuSettings.controller = ctrl;
	overridden = true;
}

void GameProfile_UseDetected()
{
	EmuSettings.controller = GameProfile_DetectedController();
	overridden = false;
}

bool GameProfile_IsOverridden() { return overridden; }

PlayersSetup GameProfile_PlayersSetup()
{
	// the Zapper takes player 2's port
	const int most = EmuSettings.controller == CTRL_PAD4 ? 4 : EmuSettings.controller == CTRL_ZAPPER ? 1 : 2;
	// Controllers chosen by the player get every place they give: the list may have the game wrong, and
	// this is the way round it. A Four Score game's count is known, so it keeps it
	const bool portsChosen = overridden && !profile.multitap &&
		(EmuSettings.controller == CTRL_PAD2 || EmuSettings.controller == CTRL_PAD4);
	// a Four Score game whose count in the data is low or missing still gets every place
	const bool counted = !portsChosen && profile.players > 0 && !(profile.multitap && profile.players < 3);
	PlayersSetup setup;
	setup.places = counted ? std::min(profile.players, most) : most;
	if(profile.multitap && EmuSettings.controller == CTRL_PAD2)
	{
		setup.notice = "Players 3 and 4 need the Four Score.";
		setup.action = "Turn on";
	}
	return setup;
}

void GameProfile_ApplyAction()
{
	GameProfile_SetController(CTRL_PAD4);
}
