/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2008-2026
 *
 * fceload.c
 *
 * NES Memory Load Game
 *
 * This performs the functions of LoadGame and iNESLoad from a single module
 * Helper function for GameCube injected ROMS
 ****************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

#include "fceultra/file.h"

#include "fceugx.h"
#include "drivers/Platform.h"
#include "drivers/safestr.h"
#include "fceusupport.h"
#include "pad.h"
#include "menu/menu.h"
#include "fileop.h"
#include "filebrowser.h"
#include "cheatmgr.h"
#include "gameprofile.h"

extern uint32 iNESGameCRC32; // ines.cpp
extern int eoptions;          // fceugx.cpp

bool romLoaded = false;

int GCMemROM(int size)
{
	bool biosError = false;

	ResetGameLoaded();

	CloseGame();
	GameInfo = new FCEUGI();

	GameInfo->filename = strdup(romFilename);
	GameInfo->archiveCount = 0;

	/*** Set some default values ***/
	GameInfo->name=0;
	GameInfo->type=GIT_CART;
	GameInfo->vidsys=(EGIV)GetFCEUTiming();
	UpdateDendy();
	GameInfo->input[0]=GameInfo->input[1]=SI_UNSET;
	GameInfo->inputfc=SIFC_UNSET;
	GameInfo->cspecial=SIS_NONE;

	/*** Set internal sound information ***/
	platform->getAudio()->getEmulatorAudio()->setSampleRate();
	FCEUI_SetSoundVolume(100); // 0-100
	FCEUI_SetLowPass(0);

	FCEUFILE * fceufp = new FCEUFILE();
	fceufp->size = size;
	fceufp->filename = romFilename;
	fceufp->mode = FCEUFILE::READ; // read only
	EMUFILE_MEMFILE *fceumem = new EMUFILE_MEMFILE(nesrom, size);
	fceufp->stream = fceumem;

	// only an iNES load sets these: start clean, so nothing is left from the last game
	iNESGameCRC32 = 0;
	eoptions &= ~NES20_FOURSCORE;

	int loadResult = iNESLoad(romFilename, fceufp, 1);

	if(loadResult == LOADER_INVALID_FORMAT)
	{
		loadResult = UNIFLoad(romFilename, fceufp);
	}

	if(loadResult == LOADER_INVALID_FORMAT)
	{
		loadResult = NSFLoad(romFilename, fceufp);
	}

	if(loadResult == LOADER_INVALID_FORMAT)
	{
		// read FDS BIOS into FDSBIOS - should be 8192 bytes
		if (FDSBIOS[1] == 0)
		{
			size_t biosSize = 0;
			char filepath[1024];

			AllocSaveBuffer ();

			if(platform->getFileSystem()->getPath(filepath, EmuSettings.loadDevice, APPFOLDER, "disksys.rom"))
				biosSize = LoadFile(filepath, SILENT);
			if(biosSize == 0 && strlen(appPath) > 0 && FormatString(filepath, sizeof(filepath), "%s/disksys.rom", appPath))
				biosSize = LoadFile(filepath, SILENT);

			if (biosSize == 8192)
			{
				memcpy(FDSBIOS, savebuffer, 8192);
			}
			else
			{
				biosError = true;

				if (biosSize > 0)
					ErrorPrompt("FDS BIOS file is invalid!");
				else
					ErrorPrompt("FDS BIOS file not found!");
			}
			FreeSaveBuffer ();
		}
		if (FDSBIOS[1] != 0)
		{
			loadResult = FDSLoad(romFilename, fceufp);
		}
	}

	delete fceufp;

	romLoaded = (loadResult == LOADER_OK);

	if (romLoaded)
	{
		FCEU_ResetVidSys();

		if(GameInfo->type!=GIT_NSF)
			if(FSettings.GameGenie)
				OpenGameGenie();
		PowerNES();
		FDSSwitchReset(); // nothing left over from the last game

		//if(GameInfo->type!=GIT_NSF)
		//	FCEU_LoadGamePalette();

		FCEU_ResetPalette();
		FCEU_ResetMessages();	// Save state, status messages, etc.
		SetupCheats();
		platform->getAudio()->getEmulatorAudio()->resetAudio();
		return 1;
	}
	else
	{
		delete GameInfo;
		GameInfo = 0;

		if(!biosError)
			ErrorPrompt("Invalid game file!");
		romLoaded = false;
		return 0;
	}
}
