/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorVideo.h
 *
 * EmulatorVideoDriver implementation for Linux: uploads the raw NES
 * framebuffer into a SDL_GPU texture and draws it as one quad.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include "../EmulatorVideoDriver.h"
#include "SdlScaleFX.h"

class SdlVideoDriver;
struct SdlTexture;

//! Draws the emulated frame through SdlVideoDriver's quad pipeline, point or bilinear sampled by
//! the videoBilinearFilter setting, with ScaleFX or sharp bilinear upscaling and scanlines on top.
//!\ingroup grp_sdl
class SdlEmulatorVideo : public EmulatorVideoDriver
{
	public:
		SdlEmulatorVideo();
		~SdlEmulatorVideo() override;
		void init(VideoDriver* videoDriver) override;
		void resetVideo() override;
		void presentFrame(const uint8_t* buffer) override;
		void presentStereoFrame(const uint8_t* bufferLeft, const uint8_t* bufferRight) override;
		void readFrameRGB24(uint8_t* dst) override;
		bool mapPointerToFrame(float canvasX, float canvasY, bool onGamePad, int* frameX, int* frameY) override;
		bool getVisibleFrameRect(int* x, int* y, int* w, int* h) override;

	private:
		void rebuildTexture(int width, int height);
		void destroyTexture();
		void drawGame();
		void syncScreenshotMetrics(int width, int height);
		// Hidden-overscan border, in NES source pixels, cropped out of the
		// texture on each side (see EmuSettings.hideOverscan). 0 when off.
		uint8_t getBorderWidth() const;
		uint8_t getBorderHeight() const;

		SdlVideoDriver* videoDriver;
		SdlTexture* texture;
		SdlScaleFX scalefx;

		// Where the game quad sits, as fractions of the screen, top-left origin
		struct FrameRect { float x, y, w, h; };
		FrameRect frame;
		// The same rect in UI-canvas pixels: what is drawn, and mirrored into gameScreenPng
		float quadX, quadY, quadWidth, quadHeight;

		// Raw NES framebuffer (palette indices) passed to the most recent
		// presentFrame() - reused by readFrameRGB24() so screenshots don't
		// need a texture readback. Only valid to dereference synchronously
		// (TakeScreenshot() runs before the emulator core produces another frame).
		const uint8_t* lastBuffer;
};
