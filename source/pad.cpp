/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2008-2026
 *
 * pad.cpp
 *
 * Controller input
 ****************************************************************************/

#include "fceugx.h"
#include "fceusupport.h"
#include "pad.h"
#include "playerseats.h"
#include "gameprofile.h"
#include "menu/menu.h"
#include "videosupport.h"
#include "filebrowser.h"
#include "button_mapping.h"
#include "fceuload.h"
#include "libgui/Gui.h"
#include "drivers/Platform.h"
#include "drivers/VideoDriver.h"
#include "drivers/EmulatorVideoDriver.h"

#define ANALOG_SENSITIVITY 30
#define RAPID_A 		256
#define RAPID_B			512

int playerMapping[4] = {0,1,2,3};

// An FDS disk switch in progress: eject, then select the next side and insert it, with the game given time to see each
enum class FdsSwitch { IDLE, EJECT, INSERT, SETTLE };
static FdsSwitch fdsSwitch = FdsSwitch::IDLE;
static int fdsSwitchFrames = 0; // emulated frames spent in the current step

static uint32 JSReturn = 0;
void *InputDPR;

static INPUTC *zapperdata[2];
static unsigned int myzappers[2][3];

uint32_t nespadmap[MAXJP]; // Original NES controller buttons
uint32_t zapperpadmap[MAXJP]; // Original NES Zapper controller buttons
uint32_t btnmap[CTRL_BTN_MAPPINGS][INPUT_HW_MAX][MAXJP]; // button mapping

void ResetControls(int consoleCtrl, int hardwareProfile)
{
	int i;

	// Original NES controller buttons
	// All other pads are mapped to this
	i=0;
	nespadmap[i++] = JOY_B;
	nespadmap[i++] = JOY_A;
	nespadmap[i++] = RAPID_B;
	nespadmap[i++] = RAPID_A; // rapid press A/B buttons
	nespadmap[i++] = JOY_SELECT;
	nespadmap[i++] = JOY_START;
	nespadmap[i++] = JOY_UP;
	nespadmap[i++] = JOY_DOWN;
	nespadmap[i++] = JOY_LEFT;
	nespadmap[i++] = JOY_RIGHT;
	nespadmap[i++] = 0; // insert coin for VS games, insert/eject/select disk for FDS

	/*** Gamecube controller Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_GAMECUBE))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_TRIGGER_ZR; // GC Z button (the GameCube pad reports Z as ZR)
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_PLUS;   // GC Start
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_TRIGGER_L;
	}

	/*** Wiimote Padmap (Sideways NES mapping) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_WIIMOTE))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_1;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_2;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = 0;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = 0;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_A;
	}

	/*** Classic Controller Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_CLASSIC))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_TRIGGER_L;
	}

	/*** Wii U Pro Controller Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_WUPC))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_WUPC][i++] = INPUT_TRIGGER_L;
	}

	/*** Wii U Gamepad (DRC) Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_DRC))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_DRC][i++] = INPUT_TRIGGER_L;
	}

	/*** Switch Pro Controller Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_SWITCH_PRO))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_TRIGGER_L;
	}

	/*** Switch Joy-Cons (pair or handheld) Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_SWITCH_JOYCONS))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_TRIGGER_L;
	}

	// A single Joy-Con's D-pad is its stick (the driver reports it as direction buttons), and SL/SR take the Select/Start
	// the other half would have

	/*** Switch left Joy-Con Padmap (sideways) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_SWITCH_JOYCON_L))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_TRIGGER_L;
	}

	/*** Switch right Joy-Con Padmap (sideways) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_SWITCH_JOYCON_R))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_TRIGGER_L;
	}

	/*** SDL gamepad Padmap (Linux). The face buttons keep the positions the Switch Pro's have: NES B on the left
	     button, NES A on the bottom one, the rapid fire buttons on the top and right. SDL names them by position,
	     where the Switch names them by label, so left is X, bottom A, top Y and right B ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_GAMEPAD))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_TRIGGER_L;
	}

	/*** Keyboard Padmap (Linux): Z is NES B, X is NES A, Q and E the rapid fire buttons, Shift Select, Tab Start ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_KEYBOARD))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_ZL;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_ZR;
	}

	/*** Nunchuk + Wiimote Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && hardwareProfile == INPUT_HW_NUNCHUK))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_TRIGGER_L;  // Nunchuk C mapped to L
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_TRIGGER_ZL; // Nunchuk Z mapped to ZL
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = 0;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = 0;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_A;
	}

	/*** Zapper : GC controller button mapping ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == INPUT_HW_GAMECUBE))
	{
		btnmap[CTRL_ZAPPER][INPUT_HW_GAMECUBE][0] = INPUT_BTN_A; // shoot
		btnmap[CTRL_ZAPPER][INPUT_HW_GAMECUBE][1] = INPUT_BTN_B; // insert coin
	}

	/*** Zapper : Wiimote button mapping ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == INPUT_HW_WIIMOTE))
	{
		btnmap[CTRL_ZAPPER][INPUT_HW_WIIMOTE][0] = INPUT_BTN_B; // shoot
		btnmap[CTRL_ZAPPER][INPUT_HW_WIIMOTE][1] = INPUT_BTN_A; // insert coin
	}

	/*** Zapper : Nunchuk + Wiimote button mapping, the same buttons as the Wiimote alone ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == INPUT_HW_NUNCHUK))
	{
		btnmap[CTRL_ZAPPER][INPUT_HW_NUNCHUK][0] = INPUT_BTN_B; // shoot
		btnmap[CTRL_ZAPPER][INPUT_HW_NUNCHUK][1] = INPUT_BTN_A; // insert coin
	}

	/*** Zapper : Classic, Pro Controller and GamePad button mapping (the stick, or the GamePad's touch screen, aims) ***/
	for(uint32_t hw : { INPUT_HW_CLASSIC, INPUT_HW_WUPC, INPUT_HW_DRC })
	{
		if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == (int)hw))
		{
			btnmap[CTRL_ZAPPER][hw][0] = INPUT_BTN_A; // shoot
			btnmap[CTRL_ZAPPER][hw][1] = INPUT_BTN_B; // insert coin
		}
	}

	/*** Zapper : Switch controllers button mapping (the stick or touch aims) ***/
	for(uint32_t hw : { INPUT_HW_SWITCH_PRO, INPUT_HW_SWITCH_JOYCONS, INPUT_HW_SWITCH_JOYCON_L, INPUT_HW_SWITCH_JOYCON_R })
	{
		if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == (int)hw))
		{
			btnmap[CTRL_ZAPPER][hw][0] = INPUT_BTN_A; // shoot
			btnmap[CTRL_ZAPPER][hw][1] = INPUT_BTN_B; // insert coin
		}
	}

	/*** Zapper : SDL gamepad button mapping (the stick aims). Shoot is on the right button, where the Switch's A is ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == INPUT_HW_GAMEPAD))
	{
		btnmap[CTRL_ZAPPER][INPUT_HW_GAMEPAD][0] = INPUT_BTN_B; // shoot
		btnmap[CTRL_ZAPPER][INPUT_HW_GAMEPAD][1] = INPUT_BTN_A; // insert coin
	}

	/*** Zapper : keyboard and mouse button mapping (the mouse aims). The left click is A, so it shoots ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_ZAPPER && hardwareProfile == INPUT_HW_KEYBOARD))
	{
		btnmap[CTRL_ZAPPER][INPUT_HW_KEYBOARD][0] = INPUT_BTN_A; // shoot
		btnmap[CTRL_ZAPPER][INPUT_HW_KEYBOARD][1] = INPUT_BTN_B; // insert coin
	}
}

/****************************************************************************
 * SetControllers
 ***************************************************************************/
void SetControllers()
{
	if(!romLoaded)
		return;

	InputDPR = &JSReturn;

	if(EmuSettings.controller == CTRL_PAD4)
		FCEUI_SetInputFourscore(1);
	else
		FCEUI_SetInputFourscore(0);

	// set defaults
	zapperdata[0]=nullptr;
	zapperdata[1]=nullptr;
	myzappers[0][0]=myzappers[1][0]=128;
	myzappers[0][1]=myzappers[1][1]=120;
	myzappers[0][2]=myzappers[1][2]=0;

	// Default ports back to gamepad
	FCEUI_SetInput(0, SI_GAMEPAD, InputDPR, 0);
	FCEUI_SetInput(1, SI_GAMEPAD, InputDPR, 0);

	if(EmuSettings.controller == CTRL_ZAPPER)
	{
		int p;
		if(GameInfo->type == GIT_VSUNI) p = 0;
		else p = 1;
		zapperdata[p] = FCEU_InitZapper(p);
		FCEUI_SetInput(p, SI_ZAPPER, myzappers[p], 1);
	}
}

// hold zapper cursor positions
static int pos_x = 0;
static int pos_y = 0;

static void UpdateCursorPosition(int chan)
{
	if (!controller[chan]) return;
	const InputPadData& pad = controller[chan]->getPadData();

	EmulatorVideoDriver* emuVideo = platform->getVideo()->getEmulatorVideo();

	// A finger on the touch screen aims where it is, whether it taps or drags: this reads the touch itself, not the
	// menu's pointer (which a drag hides). Otherwise an IR pointer does.
	const TouchGesture& touch = controller[chan]->touch();
	const bool touching = touch.active || touch.ended;
	const float ptrX = touching ? touch.x : pad.cursor_x;
	const float ptrY = touching ? touch.y : pad.cursor_y;
	const bool ptrTouch = touching ? true : pad.isTouch;

	if (touching || pad.validPointer)
	{
		int frameX, frameY;

		// The video driver maps through the game's real on-screen placement
		// (aspect correction, zoom, shift, cropping)
		if (emuVideo && emuVideo->mapPointerToFrame(ptrX, ptrY, ptrTouch, &frameX, &frameY))
		{
			pos_x = frameX;
			pos_y = frameY;
		}
		else
		{
			// No driver mapping: assume the frame fills the whole canvas
			pos_x = (int)((ptrX * NES_WIDTH) / platform->getVideo()->getScreenWidth());
			pos_y = (int)((ptrY * NES_HEIGHT) / platform->getVideo()->getScreenHeight());
		}
	}
	else
	{
		// Convert unified analog stick to cursor movement
		float sensitivity = (float)ANALOG_SENSITIVITY / 128.0f;
		float stickX = pad.stickX;
		float stickY = pad.stickY;

		if (std::abs(stickX) > sensitivity) {
			pos_x += (int)(stickX * 6.4f);
		}

		if (std::abs(stickY) > sensitivity) {
			pos_y -= (int)(stickY * 6.4f); // y-axis is inverted visually
		}
	}

	// Clamp to the visible part of the NES frame (hidden overscan is unreachable)
	int minX = 0, minY = 0, maxX = NES_WIDTH - 1, maxY = NES_HEIGHT - 1;
	int visX, visY, visW, visH;

	if (emuVideo && emuVideo->getVisibleFrameRect(&visX, &visY, &visW, &visH))
	{
		minX = visX;
		minY = visY;
		maxX = visX + visW - 1;
		maxY = visY + visH - 1;
	}

	if (pos_x > maxX) pos_x = maxX;
	if (pos_x < minX) pos_x = minX;
	if (pos_y > maxY) pos_y = maxY;
	if (pos_y < minY) pos_y = minY;
}

/****************************************************************************
 * Convert GC Joystick Readings to JOY
 ****************************************************************************/

extern int rapidAlternator;

//!Whether this channel's Zapper buttons were used, after passing them and the aim on to the Zapper
static bool DecodeZapper(unsigned short chan)
{
	if (!controller[chan]) return false;
	const InputPadData& pad = controller[chan]->getPadData();
	bool zapper_triggered = false;

	// Zapper Logic
	if (EmuSettings.controller == CTRL_ZAPPER)
	{
		int z = (GameInfo->type == GIT_VSUNI) ? 0 : 1;
		myzappers[z][2] = 0; // reset trigger

		// Poll all active hardware types for Zapper controls
		for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++)
		{
			if (!pad.hw_connected[hw]) continue;
			if (hw == INPUT_HW_WIIMOTE && pad.hw_connected[INPUT_HW_NUNCHUK]) continue;
			uint32_t hw_held = MappingProfileButtons(pad.hw_buttons_h, hw);

			if (hw_held & btnmap[CTRL_ZAPPER][hw][0]) {
				myzappers[z][2] |= 2; // Shoot
				zapper_triggered = true;
			}
			if (hw_held & btnmap[CTRL_ZAPPER][hw][1]) {
				if (GameInfo->type == GIT_VSUNI)
					FCEUI_VSUniCoin(); // Coin
				zapper_triggered = true;
			}
		}

		// A tap on the touch screen fires, where it landed. A tap is over in a frame, so the trigger is held a few, as a
		// button press would be
		static const int TOUCH_FIRE_FRAMES = 3;
		static int touchFireFrames = 0;
		if (chan == 0)
		{
			if (controller[0] && controller[0]->touch().tapped)
				touchFireFrames = TOUCH_FIRE_FRAMES;
			else if (touchFireFrames > 0)
				touchFireFrames--;
		}
		if (touchFireFrames > 0)
		{
			myzappers[z][2] |= 2; // Shoot
			zapper_triggered = true;
		}

		int zapperChan = 0;

		if (controller[1] && controller[1]->getPadData().validPointer) {
			zapperChan = 1;
		}

		UpdateCursorPosition(zapperChan);
		myzappers[z][0] = pos_x;
		myzappers[z][1] = pos_y;

		if (zapperdata[z]) {
			zapperdata[z]->Update(z, myzappers[z], 0);
		}
	}

	return zapper_triggered;
}

//!What the hardware in `pad` holds, as an NES pad
static unsigned char DecodeJoy(const InputPadData& pad, bool zapper_triggered)
{
	unsigned char J = 0;

	// Unified Stick to D-Pad translation. Not for a single Joy-Con: its stick is its D-pad, so it goes
	// through the button mapping like one
	if (!pad.hw_connected[INPUT_HW_SWITCH_JOYCON_L] && !pad.hw_connected[INPUT_HW_SWITCH_JOYCON_R])
	{
		float sensitivity = (float)ANALOG_SENSITIVITY / 128.0f;

		if (pad.stickY > sensitivity) J |= JOY_UP;
		else if (pad.stickY < -sensitivity) J |= JOY_DOWN;
		if (pad.stickX < -sensitivity) J |= JOY_LEFT;
		else if (pad.stickX > sensitivity) J |= JOY_RIGHT;
	}

	// Standard Gamepad Logic
	for (int i = 0; i < MAXJP; i++)
	{
		bool button_pressed = false;

		// Check if ANY connected hardware is triggering this specific NES mapping
		for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++)
		{
			if (!pad.hw_connected[hw]) continue;
			if (hw == INPUT_HW_WIIMOTE && pad.hw_connected[INPUT_HW_NUNCHUK]) continue;
			if (MappingProfileButtons(pad.hw_buttons_h, hw) & btnmap[CTRL_PAD][hw][i]) {
				button_pressed = true;
				break;
			}
		}

		// On the Vs. System the Zapper's second button is the coin slot, which the pad must not add to.
		// Elsewhere the two are separate devices, and a game may use both at once
		if (button_pressed && !(zapper_triggered && GameInfo->type == GIT_VSUNI)) {
			if (rapidAlternator && nespadmap[i] == RAPID_A) {
				J |= JOY_A;
			}
			else if (rapidAlternator && nespadmap[i] == RAPID_B) {
				J |= JOY_B;
			}
			else if (nespadmap[i] > 0) {
				J |= nespadmap[i];
			}
			else {
				if (GameInfo->type == GIT_FDS) {
					if (fdsSwitch == FdsSwitch::IDLE) fdsSwitch = FdsSwitch::EJECT;
				} else if (GameInfo->type == GIT_VSUNI) {
					FCEUI_VSUniCoin();
				}
			}
		}
	}

	return J;
}

void FDSSwitchReset()
{
	fdsSwitch = FdsSwitch::IDLE;
	fdsSwitchFrames = 0;
}

void FDSSwitchUpdate()
{
	switch(fdsSwitch)
	{
		case FdsSwitch::IDLE:
			return;
		case FdsSwitch::EJECT:
			FCEUI_FDSInsert(); // inserts or ejects, and a disk is in
			fdsSwitch = FdsSwitch::INSERT;
			fdsSwitchFrames = 0;
			break;
		case FdsSwitch::INSERT:
			if(fdsSwitchFrames > 60)
			{
				FCEUI_FDSSelect(); // next side
				FCEUI_FDSInsert();
				fdsSwitch = FdsSwitch::SETTLE;
				fdsSwitchFrames = 0;
			}
			break;
		case FdsSwitch::SETTLE: // ignore the button for a while
			if(fdsSwitchFrames > 200)
				FDSSwitchReset();
			break;
	}
	fdsSwitchFrames++;
}

//!The hardware of a channel that is in `mask`, as a pad of its own: for a channel split between two players
static InputPadData PadSubset(const InputPadData& all, uint32_t mask)
{
	auto larger = [](float a, float b) { return std::abs(b) > std::abs(a) ? b : a; };
	InputPadData pad;
	for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++)
	{
		if (!(mask & (1u << hw)) || !all.hw_connected[hw]) continue;
		pad.hw_connected[hw] = true;
		pad.hw_buttons_h[hw] = all.hw_buttons_h[hw];
		pad.buttons_h |= all.hw_buttons_h[hw];
		pad.stickX = larger(pad.stickX, all.hw_stickX[hw]);
		pad.stickY = larger(pad.stickY, all.hw_stickY[hw]);
		pad.substickX = larger(pad.substickX, all.hw_substickX[hw]);
		pad.substickY = larger(pad.substickY, all.hw_substickY[hw]);
	}
	return pad;
}

//! Whether this controller has both stick clicks
static bool HasStickClicks(const InputPadData& pad)
{
#if defined(HW_RVL) || defined(HW_DOL)
	(void)pad;
	return false; // the GameCube / Wii input driver reports no stick clicks
#else
	return pad.hw_connected[INPUT_HW_WUPC] || pad.hw_connected[INPUT_HW_DRC] || pad.hw_connected[INPUT_HW_SWITCH_PRO] ||
		pad.hw_connected[INPUT_HW_SWITCH_JOYCONS] || pad.hw_connected[INPUT_HW_GAMEPAD];
#endif
}

//! Whether this controller has both ZL and ZR. A single Joy-Con does not
static bool HasZLAndZR(const InputPadData& pad)
{
	return pad.hw_connected[INPUT_HW_SWITCH_PRO] || pad.hw_connected[INPUT_HW_SWITCH_JOYCONS] ||
		pad.hw_connected[INPUT_HW_CLASSIC] || pad.hw_connected[INPUT_HW_WUPC] ||
		pad.hw_connected[INPUT_HW_DRC] || pad.hw_connected[INPUT_HW_GAMEPAD];
}

//! Whether this controller has both Plus and Minus (Start and Select)
static bool HasPlusAndMinus(const InputPadData& pad)
{
	return pad.hw_connected[INPUT_HW_WIIMOTE] || pad.hw_connected[INPUT_HW_CLASSIC] || HasStickClicks(pad) ||
		pad.hw_connected[INPUT_HW_WUPC] || pad.hw_connected[INPUT_HW_DRC];
}

bool isMenuRequested()
{
	for(int i=0; i<4; i++)
	{
		if (!controller[i]) continue;
		const InputPadData& pad = controller[i]->getPadData();

		bool rightStickLeft = (pad.substickX < -0.55f);
		bool homePressed = (pad.buttons_h & INPUT_BTN_HOME);

		// The keyboard can't make the gamepad combinations, so its menu keys work whatever the setting
		if (pad.hw_connected[INPUT_HW_KEYBOARD] &&
			(pad.hw_buttons_h[INPUT_HW_KEYBOARD] & (INPUT_BTN_ESCAPE | INPUT_BTN_HOME)))
			return true;

		bool lPlusRPlusStart = (pad.buttons_h & INPUT_TRIGGER_L) &&
							   (pad.buttons_h & INPUT_TRIGGER_R) &&
							   (pad.buttons_h & INPUT_BTN_PLUS);

		// A left Joy-Con on its own has Minus where the others have Plus
		const uint32_t leftJoyConMenu = INPUT_TRIGGER_L | INPUT_TRIGGER_R | INPUT_BTN_MINUS;
		if (pad.hw_connected[INPUT_HW_SWITCH_JOYCON_L] &&
			(pad.hw_buttons_h[INPUT_HW_SWITCH_JOYCON_L] & leftJoyConMenu) == leftJoyConMenu)
			lPlusRPlusStart = true;

		bool oneTwoPlus = (pad.buttons_h & INPUT_BTN_1) &&
						  (pad.buttons_h & INPUT_BTN_2) &&
						  (pad.buttons_h & INPUT_BTN_PLUS);

		const uint32_t sticks = INPUT_THUMB_L | INPUT_THUMB_R;
		const uint32_t startSelect = INPUT_BTN_PLUS | INPUT_BTN_MINUS;
		const bool l3PlusR3 = (pad.buttons_h & sticks) == sticks;
		const bool plusMinus = (pad.buttons_h & startSelect) == startSelect;
		const uint32_t zTriggers = INPUT_TRIGGER_ZL | INPUT_TRIGGER_ZR;
		const bool zlPlusZr = (pad.buttons_h & zTriggers) == zTriggers;

		// A combination chosen on its own must not lock out a controller that can't make it
		int toggle = EmuSettings.gamepadMenuToggle;
		if ((toggle == GAMEPAD_MENU_TOGGLE_L3R3 && !HasStickClicks(pad)) ||
			(toggle == GAMEPAD_MENU_TOGGLE_PLUSMINUS && !HasPlusAndMinus(pad)) ||
			(toggle == GAMEPAD_MENU_TOGGLE_ZLZR && !HasZLAndZR(pad)))
			toggle = GAMEPAD_MENU_TOGGLE_DEFAULT;

		if (toggle == GAMEPAD_MENU_TOGGLE_HOME_RIGHTSTICK)
		{
			if (rightStickLeft || homePressed) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_LRSTART_12PLUS)
		{
			if (lPlusRPlusStart || oneTwoPlus) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_L3R3)
		{
			if (l3PlusR3) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_PLUSMINUS)
		{
			if (plusMinus) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_ZLZR)
		{
			if (zlPlusZr) return true;
		}
		else // All toggle options enabled (Plus+Minus and ZL+ZR are opt-in: games can use them)
		{
			if (rightStickLeft || homePressed || lPlusRPlusStart || oneTwoPlus || l3PlusR3) return true;
		}
	}
	return false;
}

static bool IsTurboPressedOn(const InputPadData& pad)
{
	switch(EmuSettings.turboModeButton)
	{
		case TURBO_BUTTON_RSTICK:
			if (pad.substickX > 0.55f)
				return true;
			// A single Joy-Con has no right stick: its stick click stands in
			return (pad.hw_connected[INPUT_HW_SWITCH_JOYCON_L] && (pad.hw_buttons_h[INPUT_HW_SWITCH_JOYCON_L] & INPUT_THUMB_L)) ||
				(pad.hw_connected[INPUT_HW_SWITCH_JOYCON_R] && (pad.hw_buttons_h[INPUT_HW_SWITCH_JOYCON_R] & INPUT_THUMB_L));
		case TURBO_BUTTON_A:
			return (pad.buttons_h & INPUT_BTN_A);
		case TURBO_BUTTON_B:
			return (pad.buttons_h & INPUT_BTN_B);
		case TURBO_BUTTON_X:
			return (pad.buttons_h & INPUT_BTN_X);
		case TURBO_BUTTON_Y:
			return (pad.buttons_h & INPUT_BTN_Y);
		case TURBO_BUTTON_L:
			return (pad.buttons_h & INPUT_TRIGGER_L);
		case TURBO_BUTTON_R:
			return (pad.buttons_h & INPUT_TRIGGER_R);
		case TURBO_BUTTON_ZL:
			return (pad.buttons_h & INPUT_TRIGGER_ZL);
		case TURBO_BUTTON_ZR:
			return (pad.buttons_h & INPUT_TRIGGER_ZR);
		case TURBO_BUTTON_Z: // GC Z (reported as ZR by the generic mapping)
			return (pad.buttons_h & INPUT_TRIGGER_ZR);
		case TURBO_BUTTON_C: // Nunchuk C (reported as L by the generic mapping)
			return (pad.buttons_h & INPUT_TRIGGER_L);
		case TURBO_BUTTON_1:
			return (pad.buttons_h & INPUT_BTN_1);
		case TURBO_BUTTON_2:
			return (pad.buttons_h & INPUT_BTN_2);
		case TURBO_BUTTON_PLUS:
			return (pad.buttons_h & INPUT_BTN_PLUS);
		case TURBO_BUTTON_MINUS:
			return (pad.buttons_h & INPUT_BTN_MINUS);
		case TURBO_BUTTON_L3:
			return (pad.buttons_h & INPUT_THUMB_L);
		case TURBO_BUTTON_R3:
			return (pad.buttons_h & INPUT_THUMB_R);
		default:
			return false;
	}
}

bool IsTurboModeInputPressed()
{
	const int places = GameProfile_PlayersSetup().places;
	for (int c = 0; c < PlayerSeats::COUNT; c++)
	{
		if (!controller[c]) continue;
		const InputPadData& pad = controller[c]->getPadData();
		if (PlayerSeats::PlayerFor(c, false, places) == 0)
		{
			if (IsTurboPressedOn(pad)) return true;
		}
		else if (pad.hw_connected[INPUT_HW_DRC])
		{
			// the GamePad is still Player 1 when the controller beside it is not
			if (IsTurboPressedOn(PadSubset(pad, 1u << INPUT_HW_DRC))) return true;
		}
	}
	return false;
}

void GetJoy()
{
	JSReturn = 0; // reset buttons pressed
	unsigned char pad[4] = {0};
	short i;

	platform->getInput()->update();

	// Turbo mode
	// RIGHT on c-stick and on classic ctrlr right joystick
	if (EmuSettings.turboModeEnabled)
	{
		turbomode = IsTurboModeInputPressed();
	}
	// request to go back to menu
	if(isMenuRequested())
	{
		appRequest = AppRequest::MENU;
		return; // JSReturn is 0
	}

	// Each channel adds to the player it is: every one to player 1 in a single-player game. The GamePad is
	// always player 1, so it is read apart from a channel 1 that is someone else
	const int places = GameProfile_PlayersSetup().places;
	for (i = 0; i < 4; i++)
	{
		if (!controller[i]) continue;
		const InputPadData& data = controller[i]->getPadData();
		const bool zapped = DecodeZapper(i);
		const int player = PlayerSeats::PlayerFor(i, false, places);

		if (player != 0 && data.hw_connected[INPUT_HW_DRC])
		{
			pad[0] |= DecodeJoy(PadSubset(data, 1u << INPUT_HW_DRC), zapped);
			pad[player] |= DecodeJoy(PadSubset(data, ~(1u << INPUT_HW_DRC)), zapped);
		}
		else if (player >= 0)
		{
			pad[player] |= DecodeJoy(data, zapped);
		}
	}

	// two controllers on one player must not hold opposite directions
	for (i = 0; i < 4; i++)
	{
		if ((pad[i] & (JOY_UP | JOY_DOWN)) == (JOY_UP | JOY_DOWN))
			pad[i] &= ~JOY_UP;
		if ((pad[i] & (JOY_LEFT | JOY_RIGHT)) == (JOY_LEFT | JOY_RIGHT))
			pad[i] &= ~JOY_LEFT;
	}

	JSReturn = pad[0] | pad[1] << 8 | pad[2] << 16 | pad[3] << 24;
}
