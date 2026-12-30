/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorVideo.cpp
 ***************************************************************************/
#include <math.h>
#include <string.h>
#include <algorithm>
#include "SdlEmulatorVideo.h"
#include "SdlVideoDriver.h"
#include "SdlUpscaleFilters.h"
#include "../../fceugx.h"
#include "../../videosupport.h"

bool shutter_3d_mode, anaglyph_3d_mode, eye_3d;
void Check3D() { }

namespace
{
	// How much the edges of each emulated line are darkened, 0..1
	const float SCANLINE_STRENGTH = 0.5f;

	// What fillFrame() needs to turn the core's palette-index framebuffer into RGBA
	struct FrameFill
	{
		const uint8_t * src;   // first visible pixel (the overscan border already skipped)
		int width, height;
	};

	// Converts the emulator's raw framebuffer (one palette-index byte per pixel, NES_WIDTH stride)
	// straight into the upload memory, dropping the hidden-overscan border (if any) on the way
	void FillFrame(uint8_t * dst, void * context)
	{
		const FrameFill & f = *static_cast<FrameFill *>(context);
		for(int y = 0; y < f.height; y++)
		{
			const uint8_t * srcRow = f.src + (size_t)y * NES_WIDTH;
			for(int x = 0; x < f.width; x++)
			{
				const pcpal & color = pcpalette[srcRow[x]];
				*dst++ = color.r;
				*dst++ = color.g;
				*dst++ = color.b;
				*dst++ = 255;
			}
		}
	}
}

SdlEmulatorVideo::SdlEmulatorVideo()
	: videoDriver(nullptr), texture(nullptr)
	, frame{ 0, 0, 0, 0 }
	, quadX(0), quadY(0), quadWidth(0), quadHeight(0)
	, lastBuffer(nullptr)
{
}

SdlEmulatorVideo::~SdlEmulatorVideo()
{
	destroyTexture();
}

void SdlEmulatorVideo::init(VideoDriver* driver)
{
	videoDriver = static_cast<SdlVideoDriver*>(driver);
}

/****************************************************************************
 * resetVideo
 *
 * Recomputes the on-screen placement of the game quad
 ***************************************************************************/
void SdlEmulatorVideo::resetVideo()
{
	const float canvasWidth = (float)videoDriver->getScreenWidth();
	const float canvasHeight = (float)videoDriver->getScreenHeight();
	// The picture is placed within the canvas's area of the window, which keeps its
	// shape when the window is resized
	const float tw = videoDriver->getView().width;
	const float th = videoDriver->getView().height;
	const int ratio = EmuSettings.videoAspectRatioCorrection;
	// Cropped edges are not part of the picture: the rest fills the game rect
	const float visibleW = (float)(NES_WIDTH - (getBorderWidth() << 1));
	const float visibleH = (float)(NES_HEIGHT - (getBorderHeight() << 1));

	// Base size as a fraction of the screen
	float baseW = 1.0f, baseH = 1.0f; // Stretch to Fit

	if (ratio == VIDEO_ASPECT_RATIO_PIXEL_PERFECT)
	{
		// Largest whole scale that fits both axes (never below 1x). Zoom does not apply
		const float scale = std::max(1.0f, std::min(floorf(tw / visibleW), floorf(th / visibleH)));
		baseW = visibleW * scale / tw;
		baseH = visibleH * scale / th;
	}
	else if (ratio != VIDEO_ASPECT_RATIO_STRETCH)
	{
		// Fit the picture inside the screen at its own aspect ratio
		const float shape = ratio == VIDEO_ASPECT_RATIO_4_3 ? 4.0f / 3.0f : visibleW / visibleH;
		if (tw / th > shape)
			baseW = shape * th / tw;
		else
			baseH = tw / shape / th;
	}

	const bool zoom = ratio != VIDEO_ASPECT_RATIO_PIXEL_PERFECT;
	frame.w = baseW * (zoom ? EmuSettings.videoZoomHor : 1.0f);
	frame.h = baseH * (zoom ? EmuSettings.videoZoomVert : 1.0f);

	// Centered, then shifted. The shift is saved in units of 1/640 by 1/480.
	frame.x = (1.0f - frame.w) * 0.5f + (float)EmuSettings.videoXshift / 640.0f;
	frame.y = (1.0f - frame.h) * 0.5f + (float)EmuSettings.videoYshift / 480.0f;

	// Whole target pixels, so the scanlines line up with the screen's rows
	frame.x = roundf(frame.x * tw) / tw;
	frame.y = roundf(frame.y * th) / th;
	frame.w = roundf(frame.w * tw) / tw;
	frame.h = roundf(frame.h * th) / th;

	// The menu's blurred background is drawn on the canvas, so the rect is kept in canvas pixels too
	quadX = frame.x * canvasWidth;
	quadY = frame.y * canvasHeight;
	quadWidth = frame.w * canvasWidth;
	quadHeight = frame.h * canvasHeight;

	syncScreenshotMetrics(NES_WIDTH - (getBorderWidth() << 1), NES_HEIGHT - (getBorderHeight() << 1));
}

/****************************************************************************
 * mapPointerToFrame
 *
 * Maps a UI-canvas pointer position to a pixel of the NES framebuffer
 * (XBuf coordinates, which is what the Zapper reads), through the game's
 * actual placement.
 ***************************************************************************/
bool SdlEmulatorVideo::mapPointerToFrame(float canvasX, float canvasY, bool, int* frameX, int* frameY)
{
	if (!frameX || !frameY)
		return false;
	if (frame.w <= 0.0f || frame.h <= 0.0f) // resetVideo() hasn't run yet
		return false;

	float u = ((canvasX / (float)videoDriver->getScreenWidth()) - frame.x) / frame.w;
	float v = ((canvasY / (float)videoDriver->getScreenHeight()) - frame.y) / frame.h;
	u = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
	v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);

	const int borderW = getBorderWidth();
	const int borderH = getBorderHeight();
	const int visibleW = NES_WIDTH - (borderW << 1);
	const int visibleH = NES_HEIGHT - (borderH << 1);

	int x = borderW + (int)(u * visibleW);
	int y = borderH + (int)(v * visibleH);
	if (x > borderW + visibleW - 1) x = borderW + visibleW - 1;
	if (y > borderH + visibleH - 1) y = borderH + visibleH - 1;

	*frameX = x;
	*frameY = y;
	return true;
}

/****************************************************************************
 * getVisibleFrameRect
 *
 * Cropped overscan is removed from the uploaded texture entirely and the
 * remainder is stretched to the game rect, so only this region is reachable
 ***************************************************************************/
bool SdlEmulatorVideo::getVisibleFrameRect(int* x, int* y, int* w, int* h)
{
	if (!x || !y || !w || !h)
		return false;
	*x = getBorderWidth();
	*y = getBorderHeight();
	*w = NES_WIDTH - (getBorderWidth() << 1);
	*h = NES_HEIGHT - (getBorderHeight() << 1);
	return true;
}

/****************************************************************************
 * syncScreenshotMetrics
 *
 * Publishes the game quad's on-screen rect through gameScreenPng, which the
 * pause menu's blurred background (CreateBlurredGameTexture) draws from
 ***************************************************************************/
void SdlEmulatorVideo::syncScreenshotMetrics(int width, int height)
{
	float screenWidth = (float)videoDriver->getScreenWidth();
	float screenHeight = (float)videoDriver->getScreenHeight();

	gameScreenPng.width = width;
	gameScreenPng.height = height;
	// The menu truncates width * scaleX to an int; the 0.5f keeps float
	// rounding error from dropping the last pixel and leaving a hairline gap
	gameScreenPng.scaleX = (quadWidth + 0.5f) / (float)width;
	gameScreenPng.scaleY = (quadHeight + 0.5f) / (float)height;
	gameScreenPng.xoffset = (int)((quadX + quadWidth * 0.5f) - (screenWidth * 0.5f));
	gameScreenPng.yoffset = (int)((quadY + quadHeight * 0.5f) - (screenHeight * 0.5f));
}

uint8_t SdlEmulatorVideo::getBorderWidth() const
{
	if(EmuSettings.hideOverscan == HIDEOVERSCAN_HORIZONTAL || EmuSettings.hideOverscan == HIDEOVERSCAN_BOTH)
		return 8;
	return 0;
}

uint8_t SdlEmulatorVideo::getBorderHeight() const
{
	if(EmuSettings.hideOverscan == HIDEOVERSCAN_VERTICAL || EmuSettings.hideOverscan == HIDEOVERSCAN_BOTH)
		return 8;
	return 0;
}

/****************************************************************************
 * rebuildTexture / destroyTexture
 *
 * The game texture is recreated only when the emulator's rendered
 * width/height actually changes (see presentFrame), not every frame.
 ***************************************************************************/
void SdlEmulatorVideo::destroyTexture()
{
	if (!texture)
		return;

	// Handed back through the renderer: it is held until the frame that may still draw it has retired
	videoDriver->retireTexture(texture);
	texture = nullptr;
}

void SdlEmulatorVideo::rebuildTexture(int width, int height)
{
	destroyTexture();
	if (width <= 0 || height <= 0)
		return;

	texture = videoDriver->createTexture(width, height, false);
}

/****************************************************************************
 * drawGame
 *
 * Records the uploaded frame, through the selected filters, into the screen
 ***************************************************************************/
void SdlEmulatorVideo::drawGame()
{
	const bool sharp = EmuSettings.videoUpscalingFilter == UPSCALE_SHARP_BILINEAR;
	const float scanlines = EmuSettings.videoScanlines ? SCANLINE_STRENGTH : 0.0f;
	bool linear = EmuSettings.videoBilinearFilter || sharp;
	const SdlTexture* source = texture;

	// The ScaleFX passes draw offscreen, so they go first
	if(EmuSettings.videoUpscalingFilter != UPSCALE_SCALEFX)
		scalefx.release();
	else if(scalefx.run(videoDriver, texture))
	{
		source = scalefx.output();
		linear = true; // the 3x result is resampled to the quad
	}

	// The picture may not fill the screen (aspect correction, zoom): the rest is black
	const float canvasWidth = (float)videoDriver->getScreenWidth();
	const float canvasHeight = (float)videoDriver->getScreenHeight();
	const float screen[8] = { 0, 0, canvasWidth, 0, canvasWidth, canvasHeight, 0, canvasHeight };
	videoDriver->drawQuad(SdlVideoDriver::Pipeline::Color, nullptr, screen, PixelColor{ 0, 0, 0, 255 });

	const float quad[8] = { quadX, quadY, quadX + quadWidth, quadY, quadX + quadWidth, quadY + quadHeight, quadX, quadY + quadHeight };
	if(sharp || scanlines > 0.0f)
		videoDriver->drawFiltered(source, quad, linear, frame.w * videoDriver->getView().width, frame.h * videoDriver->getView().height, sharp, scanlines, (float)texture->height);
	else
		videoDriver->drawQuad(SdlVideoDriver::Pipeline::Texture, source, quad, PixelColor{ 255, 255, 255, 255 }, nullptr, linear);
}

/****************************************************************************
 * presentFrame
 ***************************************************************************/
void SdlEmulatorVideo::presentFrame(const uint8_t* buffer)
{
	if(!buffer)
		return;

	lastBuffer = buffer;

	if(videoDriver->isForeground())
	{
		const int width = NES_WIDTH - (getBorderWidth() << 1);
		const int height = NES_HEIGHT - (getBorderHeight() << 1);

		if(!texture || texture->width != width || texture->height != height)
			rebuildTexture(width, height);

		if(texture)
		{
			FrameFill fill = { buffer + (getBorderHeight() * NES_WIDTH) + getBorderWidth(), width, height };
			videoDriver->uploadTextureFilled(texture, width, height, FillFrame, &fill);

			drawGame();
		}
	}

	videoDriver->endFrame();
}

/****************************************************************************
 * presentStereoFrame
 ***************************************************************************/
void SdlEmulatorVideo::presentStereoFrame(const uint8_t* bufferLeft, const uint8_t*)
{
	presentFrame(bufferLeft);
}

/****************************************************************************
 * readFrameRGB24
 *
 * Converts straight from the emulator's raw framebuffer (same source as
 * the upload) rather than reading back the texture
 ***************************************************************************/
void SdlEmulatorVideo::readFrameRGB24(uint8_t* dst)
{
	if(!dst || !lastBuffer)
		return;

	uint8_t borderWidth = getBorderWidth();
	uint8_t borderHeight = getBorderHeight();
	uint32_t width = NES_WIDTH - (borderWidth << 1);
	uint32_t height = NES_HEIGHT - (borderHeight << 1);
	const uint8_t* src = lastBuffer + (borderHeight * NES_WIDTH) + borderWidth;

	for(uint32_t y = 0; y < height; y++)
	{
		const uint8_t* srcRow = src + y * NES_WIDTH;
		uint8_t* dstRow = dst + y * width * 3;
		for(uint32_t x = 0; x < width; x++)
		{
			const pcpal& color = pcpalette[srcRow[x]];
			dstRow[x * 3 + 0] = color.r;
			dstRow[x * 3 + 1] = color.g;
			dstRow[x * 3 + 2] = color.b;
		}
	}

	// Reflects the (possibly cropped) size back to TakeScreenshot()/menu.cpp,
	// with the scale re-derived for that size so it still fills the quad
	syncScreenshotMetrics((int)width, (int)height);
}
