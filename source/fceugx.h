/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2008-2026
 *
 * fceugx.h
 *
 * This file controls overall program flow. Most things start and end here!
 ****************************************************************************/

#ifndef _FCEUGX_H_
#define _FCEUGX_H_

#include <unistd.h>

#include "drivers/InputDriver.h"
#include "drivers/FileSystemDriver.h"
#include "fceultra/driver.h"

#define APPNAME			"FCE Ultra GX"
#define APPVERSION		"4.1.0"
#define APPFOLDER 		"fceugx"
#define PREF_FILE_NAME	"settings.xml"

#define MAXPATHLEN 1024
#define NOTSILENT 0
#define SILENT 1

enum {
    SAVEFOLDER_SAVES = 0,
    SAVEFOLDER_CHEATS,
    SAVEFOLDER_LENGTH
};

enum {
    LOADFOLDER_ROMS = 0,
    LOADFOLDER_SCREENSHOTS,
    LOADFOLDER_COVERS,
    LOADFOLDER_ARTWORK,
    LOADFOLDER_LENGTH
};

typedef struct {
    int id;
    const char *name;
} FolderDef;

const FolderDef saveFolder[] = {
    { SAVEFOLDER_SAVES,  "saves" },
    { SAVEFOLDER_CHEATS, "cheats" }
};

const FolderDef loadFolder[] = {
    { LOADFOLDER_ROMS,        "roms" },
    { LOADFOLDER_SCREENSHOTS, "screenshots" },
    { LOADFOLDER_COVERS,      "covers" },
    { LOADFOLDER_ARTWORK,     "artwork" }
};

enum 
{
	FILE_RAM,
	FILE_STATE,
	FILE_ROM,
	FILE_CHEAT
};

// What is saved and loaded without being asked (see savemode.h)
enum {
	SAVEMODE_SNAPSHOT = 0,	// resume exactly where you left off
	SAVEMODE_GAMESAVE,		// keep the game's own save file; every start is a fresh boot
	SAVEMODE_MANUAL,		// nothing is saved or loaded unless asked
	SAVEMODE_LENGTH
};

enum {
	BROWSERVIEW_LIST = 0,		// the game list as rows (always available)
	BROWSERVIEW_COVERFLOW,		// covers in a flow; needs the cover memory (coverflow/CoverMemory.h)
	BROWSERVIEW_GRID,			// covers in a grid; same
	BROWSERVIEW_LENGTH
};

enum {
	PREVIEWIMAGE_SCREENSHOT = 0,
	PREVIEWIMAGE_COVER,
	PREVIEWIMAGE_ARTWORK,
	PREVIEWIMAGE_LENGTH
};

enum {
	// Stored in the settings file, so the values must not change. The menu has its own order
	VIDEO_ASPECT_RATIO_STRETCH = 0,
	VIDEO_ASPECT_RATIO_4_3,
	VIDEO_ASPECT_RATIO_PIXEL_PERFECT, // GameCube / Wii treat this as Square Pixels
	VIDEO_ASPECT_RATIO_SQUARE,
	VIDEO_ASPECT_RATIO_LENGTH
};

// The shape of the TV, which only a GameCube has to be told
enum {
	TV_SHAPE_4_3 = 0,
	TV_SHAPE_16_9,
	TV_SHAPE_LENGTH
};

enum {
	VIDEO_HW_SOFTEN_OFF = 0,
	VIDEO_HW_SOFTEN_AUTO,
	VIDEO_HW_SOFTEN_SHARP,
	VIDEO_HW_SOFTEN_SOFT,
	VIDEO_HW_SOFTEN_LENGTH
};

enum {
	VIDEOMODE_AUTO = 0,
	VIDEOMODE_NTSC,
	VIDEOMODE_PROGRESSIVE,
	VIDEOMODE_PAL,
	VIDEOMODE_PAL60,
	VIDEOMODE_ORIGINAL_240P,
	VIDEOMODE_LENGTH
};

enum {
	HIDEOVERSCAN_OFF = 0,
	HIDEOVERSCAN_VERTICAL,
	HIDEOVERSCAN_HORIZONTAL,
	HIDEOVERSCAN_BOTH,
	HIDEOVERSCAN_LENGTH
};

enum {
	GAMEPAD_MENU_TOGGLE_DEFAULT = 0,
	GAMEPAD_MENU_TOGGLE_HOME_RIGHTSTICK,
	GAMEPAD_MENU_TOGGLE_LRSTART_12PLUS,
	GAMEPAD_MENU_TOGGLE_L3R3,
	GAMEPAD_MENU_TOGGLE_PLUSMINUS,
	GAMEPAD_MENU_TOGGLE_ZLZR,
	GAMEPAD_MENU_TOGGLE_LENGTH
};

enum {
	TIMING_NTSC = 0,
	TIMING_PAL,
	TIMING_AUTOMATIC,
	TIMING_DENDY,
	TIMING_LENGTH
};

enum
{
	CTRL_PAD,
	CTRL_ZAPPER,
	CTRL_PAD2,
	CTRL_PAD4,
	CTRL_LENGTH
};

#define CTRL_BTN_MAPPINGS 2 // CTRL_PAD and CTRL_ZAPPER

const char ctrlName[6][20] =
{ "NES Controller", "NES Zapper", "NES Controllers (2)", "NES Controllers (4)" };

enum 
{
	LANG_JAPANESE = 0,
	LANG_ENGLISH,
	LANG_GERMAN,
	LANG_FRENCH,
	LANG_SPANISH,
	LANG_ITALIAN,
	LANG_DUTCH,
	LANG_SIMP_CHINESE,
	LANG_TRAD_CHINESE,
	LANG_KOREAN,
	LANG_PORTUGUESE,
	LANG_BRAZILIAN_PORTUGUESE,
	LANG_CATALAN,
	LANG_TURKISH,
	LANG_SWEDISH,
	LANG_LENGTH
};

enum {
	TURBO_BUTTON_RSTICK = 0,
	TURBO_BUTTON_A,
	TURBO_BUTTON_B,
	TURBO_BUTTON_X,
	TURBO_BUTTON_Y,
	TURBO_BUTTON_L,
	TURBO_BUTTON_R,
	TURBO_BUTTON_ZL,
	TURBO_BUTTON_ZR,
	TURBO_BUTTON_Z,
	TURBO_BUTTON_C,
	TURBO_BUTTON_1,
	TURBO_BUTTON_2,
	TURBO_BUTTON_PLUS,
	TURBO_BUTTON_MINUS,
	TURBO_BUTTON_L3,
	TURBO_BUTTON_R3,
	TURBO_BUTTON_LENGTH
};

struct SEmuSettings
{
	int		saveMode;
    int		loadDevice; // For ROMS: Auto, SD, DVD, USB, Network Share
	int		saveDevice; // For Cartridge Saves, Snapshots, Prefs: Auto, SD, USB, Network Share
	char	loadFolder[MAXPATHLEN]; // Path to game files
	char	lastFileLoaded[MAXPATHLEN]; //Last file loaded filename
	char	saveFolder[MAXPATHLEN]; // Path to save files
	char	cheatFolder[MAXPATHLEN]; // Path to cheat files
	char	screenshotsFolder[MAXPATHLEN]; // Path to screenshot files
	char	coverFolder[MAXPATHLEN]; 	// Path to cover files
	char	artworkFolder[MAXPATHLEN]; 	// Path to artwork files
	bool	autoloadGame;
	
	SmbShareInfo smbShare; // host/share/user/password for DEVICE_SMB

	int		videoMode;
	int		videoAspectRatioCorrection;
	int		tvShape; // GameCube only
	bool	videoBilinearFilter;
	int		videoHardwareSoften;
	bool	videoScanlines;
	int		videoUpscalingFilter;
	float	videoZoomHor;
	float	videoZoomVert;
	int		videoXshift;
	int		videoYshift;
	int		currentPalette;
	int		hideOverscan; // 0 = off, 1 = vertical, 2 = horizontal, 3 = both

	bool	crosshair;
	bool	spriteLimit;
	bool	gameGenie;
	int		timing;
	int		controller;
	int		wiimoteOrientation;
	int		exitAction;
	int		musicVolume;
	int		sfxVolume;
	bool	rumble;
	bool	stickPointer; // the left stick moves a pointer in the menu
	int 	language;
	int		previewImage;
	int		browserView;	// BROWSERVIEW_*
	bool	turboModeEnabled;
	int		turboModeButton;
	int		gamepadMenuToggle;
};

void ExitApp();
extern struct SEmuSettings EmuSettings;
enum class AppRequest { NONE, MENU };
extern AppRequest appRequest;
extern char appPath[];

#endif
