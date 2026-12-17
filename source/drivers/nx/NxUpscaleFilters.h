/****************************************************************************
 * FCE Ultra GX
 * Daryl Borth 2008-2026
 *
 * NxUpscaleFilters.h
 *
 * The upscaling filters the Switch build offers. There are none yet: the picture is drawn
 * with the plain point or bilinear sampling of the Video options.
 ****************************************************************************/
#pragma once

enum UpscaleFilter {
	UPSCALE_NONE = 0,
	NUM_UPSCALE_FILTERS
};

const char* GetUpscaleFilterName (int filterID);
