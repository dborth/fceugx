/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2008-2026
 *
 * fceugx.cpp
 *
 * This file controls overall program flow. Most things start and end here!
 ****************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

#include "fceugx.h"
#include "fceuload.h"
#include "fceustate.h"
#include "fceuram.h"
#include "savemode.h"
#include "fceusupport.h"
#include "menu/menu.h"
#include "preferences.h"
#include "fileop.h"
#include "bundle.h"
#include "filebrowser.h"
#include "videosupport.h"
#include "pad.h"
#include "filelist.h"
#include "font_ttf.h"
#include "fceultra/types.h"
#include "libgui/Gui.h"

#include "drivers/Platform.h"
#include "drivers/Thread.h"
#if defined(HW_RVL) || defined(HW_DOL)
#include "drivers/ogc/videofilters.h"
#endif

#ifdef HW_DOL
	#include "drivers/ogc/gamecube/vm/vmalloc.h"
#endif

#ifdef HW_DOL
#include "drivers/ogc/gamecube/GameCubePlatform.h"
static GameCubePlatform platformInstance;
#elif HW_RVL
#include "drivers/ogc/wii/WiiPlatform.h"
static WiiPlatform platformInstance;
#elif __WIIU__
#include "drivers/wut/WutPlatform.h"
static WutPlatform platformInstance;
#endif
#ifdef __SWITCH__
Platform* NxGetPlatform(); // drivers/nx/NxPlatform.cpp
Platform* platform = NxGetPlatform();
#else
Platform* platform = &platformInstance;
#endif

AppRequest appRequest = AppRequest::NONE;

static uint8 *gfx=0;
static int32 *sound=0;
static int32 ssize=0;
char appPath[1024] = { 0 };

unsigned char * nesrom = nullptr;
int eoptions=0;

static bool autoboot = false;
static void SaveAppDataBeforeRelease();

/****************************************************************************
* main
 * This is where it all happens!
 ***************************************************************************/

#ifdef HW_RVL
int main(int argc, char *argv[])
#else
int main(int, char *[])
#endif
{
	PlatformConfig platformConfig;
	platformConfig.canvasWidth = 640;
	platformConfig.canvasHeight = 480;
#if defined(__WIIU__) || defined(__SWITCH__)
	platformConfig.assetScaleX = 3.0f;
	platformConfig.assetScaleY = 2.25f;
#endif
	platform->init(platformConfig);
	platform->setSaveHandler(SaveAppDataBeforeRelease);

	InitFileOpThreads();

	void * decodeScratch = malloc(IMAGE_DECODE_SCRATCH_SIZE);
	GuiImageData::setDecodeScratch(decodeScratch, IMAGE_DECODE_SCRATCH_SIZE);

	fontSystem = new GuiTextRenderer(font_ttf, font_ttf_size, platform->getVideo()->getGlyphRenderer(), platform->getVideo()->getUIScale());

	DefaultSettings();
	ApplySettings();
	platform->getVideo()->startMenuVideo();
	
	#ifdef HW_RVL
	// store path app was loaded from
	if(argc > 0 && argv[0] != nullptr)
		CreateAppPath(argv[0]);
	#elif defined(__SWITCH__)
	if(platform->getFileSystem()->getPath(appPath, sizeof(appPath), DEVICE_SD, APPFOLDER))
		CreateDirectory(appPath);
	#endif

	savebuffer = (unsigned char *)memalign(FILE_BUFFER_ALIGN,SAVEBUFFERSIZE);
#ifdef HW_DOL
	browserList = (BROWSERENTRY *)vm_malloc(sizeof(BROWSERENTRY)*MAX_BROWSER_SIZE);
	nesrom = (unsigned char *)vm_malloc(1024*1024*4);
#else
	browserList = (BROWSERENTRY *)memalign(32,sizeof(BROWSERENTRY)*MAX_BROWSER_SIZE);
	nesrom = (unsigned char *)memalign(FILE_BUFFER_ALIGN,1024*1024*4);
#endif

	InitGUIThreads();

	if (!FCEUI_Initialize())
		ExitApp();

	FCEUI_SetGameGenie(1); // 0 - OFF, 1 - ON
	
	FDSBIOS=(uint8 *)malloc(8192);
	memset(FDSBIOS, 0, 8192); // clear FDS BIOS memory

	FCEUI_SetSoundQuality(1); // 0 - low, 1 - high, 2 - high (alt.)
	int currentTiming = 0;

#ifdef HW_RVL
	if(argc > 2 && argv[1] != nullptr && argv[2] != nullptr) {
		LoadPrefs();
		if(strncmp(argv[1], "sd", 2) == 0)
		{
			EmuSettings.saveDevice = DEVICE_SD;
			EmuSettings.loadDevice = DEVICE_SD;
		}
		else if(strncmp(argv[1], "usb", 3) == 0)
		{
			EmuSettings.saveDevice = DEVICE_USB;
			EmuSettings.loadDevice = DEVICE_USB;
		}
		SavePrefs();

		EmuSettings.autoloadGame = AutoloadGame(argv[1], argv[2]);
		autoboot = EmuSettings.autoloadGame;
	}
#endif

#ifdef __WIIU__
	// A game bundled in this .wuhb (bundle.h): start straight into it. The Wii U has no launch
	// arguments, so the game travels inside the app. The menu then has Exit where it has Main Menu.
	if(LoadBundledGame())
	{
		EmuSettings.autoloadGame = true;
		autoboot = true;
	}
#endif

	while (!platform->shouldExit()) // main loop
	{
		if(!autoboot) {
			platform->getAudio()->startMenuAudio();

			SetStickPointerEnabled(true); // In the menu the left stick moves the pointer; in the game it does not

			if(!romLoaded)
				MainMenu(MENU_GAMESELECTION);
			else
				MainMenu(MENU_GAME);

			SetStickPointerEnabled(false);
		}

		platform->getAudio()->stopMenuAudio();

		if(platform->shouldExit()) {
			break;
		}

		WaitForBackgroundTasks(15000);

		if(currentTiming != EmuSettings.timing)
		{
			GameInfo->vidsys=(EGIV)GetFCEUTiming();
			UpdateDendy();
			FCEU_ResetVidSys();
		}

		currentTiming = EmuSettings.timing;
#if defined(HW_RVL) || defined(HW_DOL)
		SelectFilterMethod(EmuSettings.videoUpscalingFilter); // Initialize / Re-evaluate active filter
#endif
		autoboot = false;
		appRequest = AppRequest::NONE;
		MarkLiveStateChanged();
		platform->getAudio()->startEmulatorAudio();

		platform->getVideo()->getEmulatorVideo()->resetVideo();
		SetControllers();
		setFrameTimer(); // set frametimer method before emulation
		SetPalette();
		FCEUI_DisableSpriteLimitation(EmuSettings.spriteLimit ^ 1);

		fskip=0;
		fskipc=0;
		frameskip=0;

		while(appRequest == AppRequest::NONE) // emulation loop
		{
			SystemEvent event = platform->getSystemEvent(); // poll exactly once per iteration
			if(platform->isExiting() || event == SystemEvent::ShutdownRequested)
				break;

			fskip = 0;
			
			if(turbomode)
			{
				fskip = 1;
								
				if(fskipc >= 18)
				{
					fskipc = 0;
					fskip = 0;
				}
				else
				{
					fskipc++;
				}
			}
			else if(frameskip)
				fskip = 1; // behind real time (set by SyncSpeed)

			Check3D();

			FCEUI_Emulate(&gfx, &sound, &ssize, fskip);

			if (!shutter_3d_mode && !anaglyph_3d_mode)
				FCEUD_Update(gfx, sound, ssize);
			else if (eye_3d)
				FCEUD_UpdateRight(gfx, sound, ssize);
			else
				FCEUD_UpdateLeft(gfx, sound, ssize);

			SyncSpeed();

			if(event == SystemEvent::ResetRequested)
				PowerNES(); // reset game
		} // emulation loop

		platform->getAudio()->stopEmulatorAudio();
		TakeScreenshot();
		MarkScreenshotCurrent();

		// Left for the menu (not for good, which ExitApp() saves for): the first time, there is no Auto Snapshot yet
		if(appRequest == AppRequest::MENU && !platform->isExiting())
			AutoSnapshotOnFirstMenuReturn();

		platform->getVideo()->startMenuVideo();
	} // main loop
	ExitApp();
}

// Everything that has to reach storage before we can go away
// screenshotIsCurrent: the game isn't still running, so its last screenshot is up to date
static void SaveAppData(bool screenshotIsCurrent)
{
	SavePrefsAndWait(); // exit is the one time we wait for settings to reach the device

	AutoSaveOnQuit(screenshotIsCurrent);
}

// Wii U: the OS is about to take the foreground away (HOME menu, power
// button, closing the app) - the last chance to write to storage.
static void SaveAppDataBeforeRelease()
{
	if (platform->isExiting())
		return; // ExitApp() has the foreground and saves for itself

	SaveAppData(false); // the game may still be running
}

void ExitApp()
{
	platform->getInput()->haltRumble();
	// Closed by the OS from the background: SaveAppDataBeforeRelease() has saved, and we can't write any more
	if (platform->getStatus() != Status::Closed)
		SaveAppData(true);

	// Generic safety net: stop and join every Thread still outstanding
	Thread::JoinAll();

	platform->requestExit(EmuSettings.exitAction, autoboot);
}
