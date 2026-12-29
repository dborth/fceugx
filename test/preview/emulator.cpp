/****************************************************************************
 * FCE Ultra GX host preview
 *
 * Stand-ins for what the menus reach in the NES core and the emulator's video
 * and audio drivers. Nothing is emulated. When a menu change calls something
 * new, the link fails: add it here.
 ***************************************************************************/
#include <stdlib.h>
#include <string.h>
#include "HostPlatform.h"
#include "drivers/EmulatorAudioDriver.h"
#include "drivers/EmulatorVideoDriver.h"
#include "drivers/sdl/SdlUpscaleFilters.h"
#include "fceultra/types.h"
#include "fceultra/git.h"
#include "fceultra/fceu.h"
#include "fceultra/driver.h"
#include "fceultra/cart.h"
#include "fceultra/cheat.h"
#include "fceultra/ines.h"
#include "fceultra/fds.h"
#include "fceultra/nsf.h"
#include "fceultra/unif.h"
#include "fceultra/input.h"
#include "fceultra/state.h"

namespace {
struct Video : EmulatorVideoDriver
{
	void init(VideoDriver *) override {}
	void resetVideo() override {}
	void presentFrame(const uint8_t *) override { HostGameFrame(); }
	void presentStereoFrame(const uint8_t *, const uint8_t *) override { HostGameFrame(); }
	// the screenshot the menus show behind themselves: a test card, so dimming and overlays can be judged
	void readFrameRGB24(uint8_t * dst) override
	{
		for(int y = 0; y < 240; y++)
			for(int x = 0; x < 256; x++, dst += 3)
			{
				const bool check = ((x / 32) + (y / 32)) & 1;
				dst[0] = check ? 90 : 40;
				dst[1] = check ? 140 : (uint8_t)(y);
				dst[2] = check ? 200 : (uint8_t)(x);
			}
	}
} video;

struct Audio : EmulatorAudioDriver
{
	void init() override {}
	void resetAudio() override {}
	void stopAudio() override {}
	void playSound(const int32_t *, int) override {}
	void updateSampleRate(int) override {}
	void setSampleRate() override {}
} audio;
}

EmulatorVideoDriver * HostEmulatorVideo() { return &video; }
EmulatorAudioDriver * HostEmulatorAudio() { return &audio; }

const char * GetUpscaleFilterName(int filter)
{
	return filter == UPSCALE_SCALEFX ? "ScaleFX" : filter == UPSCALE_SHARP_BILINEAR ? "Sharp Bilinear" : "None";
}

// ---- the NES core
uint8 * FDSBIOS = nullptr;
uint8 * GENIEROM = nullptr;
FCEUGI * GameInfo = nullptr;
FCEUS FSettings;
CartInfo iNESCart, UNIFCart;
int geniestage = 0;
bool shutter_3d_mode = false, anaglyph_3d_mode = false, eye_3d = false;
int rapidAlternator = 0;

FCEUGI::FCEUGI() {}
FCEUGI::~FCEUGI() {}
bool FCEUI_Initialize() { return true; }
void FCEUI_CloseGame() {}
// presents a frame, so the app's own input handling (and its way back to the menu) runs
void FCEUI_Emulate(uint8 ** gfx, int32 ** sound, int32 * samples, int)
{
	static uint8 frame[256 * 256];
	*gfx = frame;
	*sound = nullptr;
	*samples = 0;
}
void Check3D() {}
void AddCheatEntry(const char *, uint32, uint8, int, int, int) {}
int FCEUI_GetCheat(uint32, std::string *, uint32 *, uint8 *, int *, int *, int *) { return 0; }
int FCEUI_ToggleCheat(uint32) { return 0; }
void FCEU_PowerCheats() {}
void RebuildSubCheats() {}
void FCEUI_DisableSpriteLimitation(int) {}
void FCEUI_SetGameGenie(bool) {}
void FCEUI_SetSoundQuality(int) {}
void FCEUI_SetSoundVolume(uint32) {}
void FCEUI_SetLowPass(int) {}
void FCEUI_SetInput(int, ESI, void *, int) {}
void FCEUI_SetInputFourscore(bool) {}
void FCEUI_VSUniCoin() {}
void FCEUI_FDSInsert() {}
void FCEUI_FDSSelect() {}
int FCEUI_GetCurrentVidSystem(int * first, int * last) { if(first) *first = 0; if(last) *last = 239; return 0; }
bool FCEUSS_LoadFP(EMUFILE *, ENUM_SSLOADPARAMS) { return false; }
bool FCEUSS_SaveMS(EMUFILE *, int) { return false; }
void FCEU_CloseGenie() {}
INPUTC * FCEU_InitZapper(int) { return nullptr; }
void FCEU_ResetMessages() {}
void FCEU_ResetPalette() {}
void FCEU_ResetVidSys() {}
void PowerNES() {}
void ResetNES() {}
void ResetGameLoaded() {}
int FDSLoad(const char *, FCEUFILE *) { return 0; }
int NSFLoad(const char *, FCEUFILE *) { return 0; }
// the loaded cartridge: the application asks for its CRC (ines.cpp)
uint32 iNESGameCRC32 = 0;

// every ROM "loads". PREVIEW_CRC=24598791 makes it one the database knows (Duck Hunt)
int iNESLoad(const char *, FCEUFILE *, int)
{
	const char * crc = getenv("PREVIEW_CRC");
	iNESGameCRC32 = crc ? (uint32)strtoul(crc, nullptr, 16) : 0;
	return LOADER_OK;
}
int UNIFLoad(const char *, FCEUFILE *) { return 0; }
uint16_t little_endian_conv_16(uint16_t v) { return v; }
uint32_t little_endian_conv_32(uint32_t v) { return v; }

