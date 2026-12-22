/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorAudio.cpp
 ***************************************************************************/
#include <string.h>
#include "SdlEmulatorAudio.h"
#include "../Platform.h"

// Declared here rather than by including the core's driver.h, whose types would otherwise be pulled
// into this file along with SDL's
void FCEUI_Sound(int Rate);
extern int turbomode;

namespace
{
	inline bool isForeground() { return platform->getStatus() == Status::Running; }
}

SdlEmulatorAudio::SdlEmulatorAudio()
{
	memset(ring, 0, sizeof(ring));
}

SdlEmulatorAudio::~SdlEmulatorAudio() {}

void SdlEmulatorAudio::init()
{
	// The output is 48 kHz, and the core is asked for that rate
	samplerate = 48000;
}

void SdlEmulatorAudio::resetAudio()
{
	// Called when loading a new game - wipe any stale buffered audio so playback
	// doesn't open with leftovers from whatever was running before.
	MutexLock guard(lock);
	memset(ring, 0, sizeof(ring));
	writtenTotal = 0;
	readTotal = 0;
	playing = false;
	rateState = RATE_STATE_NEUTRAL;
	resamplePos = 0;
	lastSample = 0;
}

void SdlEmulatorAudio::stopAudio()
{
	MutexLock guard(lock);
	enabled = false;
	playing = false;
}

void SdlEmulatorAudio::startAudio()
{
	MutexLock guard(lock);
	enabled = true;
}

/****************************************************************************
 * selectResampleStep
 *
 * Dynamic-rate control with discrete states and hysteresis, expressed as a
 * resample step because FCEUX has no cheap way to change its output rate
 * mid-stream.
 ***************************************************************************/
uint32_t SdlEmulatorAudio::selectResampleStep(uint32_t queued)
{
	// Steer only while the mixer is actually draining the queue, and never
	// in fast-forward, where overflow is dropped instead.
	if(!playing || turbomode)
	{
		rateState = RATE_STATE_NEUTRAL;
		return STEP_NEUTRAL;
	}

	if(rateState == RATE_STATE_DRAINING && queued <= HIGH_RELEASE)
		rateState = RATE_STATE_NEUTRAL;
	else if(rateState == RATE_STATE_FILLING && queued >= LOW_RELEASE)
		rateState = RATE_STATE_NEUTRAL;

	if(queued > HIGH_WATER)
		rateState = RATE_STATE_DRAINING;
	else if(queued < LOW_WATER)
		rateState = RATE_STATE_FILLING;

	if(rateState == RATE_STATE_DRAINING)
		return (queued >= HIGH_CRITICAL) ? STEP_EMERGENCY_DRAIN : STEP_DRAIN;
	if(rateState == RATE_STATE_FILLING)
		return (queued <= CRITICAL) ? STEP_EMERGENCY_FILL : STEP_FILL;
	return STEP_NEUTRAL;
}

void SdlEmulatorAudio::playSound(const int32_t* buffer, int count)
{
	if(count <= 0 || !isForeground())
		return;

	MutexLock guard(lock);

	const uint64_t queued64 = writtenTotal - readTotal;
	const uint32_t queued = (queued64 > RING_SAMPLES) ? RING_SAMPLES : (uint32_t)queued64;
	const uint32_t step = selectResampleStep(queued);

	// Room left before the queue is full - never overwrite samples the mixer hasn't
	// taken yet, and drop the overflow rather than block the emulation thread.
	const uint32_t avail = (queued < MAX_QUEUED) ? (MAX_QUEUED - queued) : 0;
	if(avail == 0)
		return;

	// Resample straight into the ring. Output sample k sits at 16.16
	// position resamplePos + k*step in the input, where index -1 is the
	// previous buffer's last sample, and is linearly interpolated. At the
	// neutral step every position is a whole number, so this is an exact
	// copy of the input.
	uint32_t pos = (uint32_t)(writtenTotal % RING_SAMPLES);
	uint32_t written = 0;
	const int64_t lastPos = (int64_t)(count - 1) << 16;

	// A rate correction leaves a fraction behind. Drop it once back at the neutral step,
	// or every later sample is interpolated, which muffles the sound for good
	if(step == STEP_NEUTRAL)
		resamplePos = (resamplePos + 0x8000) & ~(int64_t)0xFFFF;

	int64_t p = resamplePos;
	bool full = false;
	while(p <= lastPos)
	{
		if(written == avail)
		{
			full = true;
			break;
		}

		const int32_t i = (int32_t)(p >> 16);
		const uint32_t frac = (uint32_t)(p & 0xffff);
		const int32_t a = (i < 0) ? lastSample : (int16_t)buffer[i];
		int32_t out = a;
		if(frac)
		{
			// p <= lastPos with a fraction means i < count - 1
			const int32_t b = (int16_t)buffer[i + 1];
			out = a + (int32_t)(((int64_t)(b - a) * frac) >> 16);
		}

		ring[pos] = (int16_t)out;
		if(++pos == RING_SAMPLES)
			pos = 0;
		written++;
		p += step;
	}

	// Carry the position into the next buffer, whose index -1 is this one's
	// last sample. If the ring filled up the rest of this buffer was
	// dropped, so just start the next one clean.
	resamplePos = full ? 0 : p - ((int64_t)count << 16);
	lastSample = (int16_t)buffer[count - 1];

	writtenTotal += written;

	if(enabled && !playing && (writtenTotal - readTotal) >= START_LEVEL)
		playing = true;
}

void SdlEmulatorAudio::mixInto(float * mix, int frames)
{
	MutexLock guard(lock);

	if(!enabled || !playing)
		return;

	uint64_t queued = writtenTotal - readTotal;
	int take = frames;
	if((uint64_t)take > queued)
	{
		// Ran dry: play what there is, and wait for START_LEVEL again rather than
		// stutter through a queue that is refilling a frame at a time
		take = (int)queued;
		playing = false;
	}

	const float scale = 1.0f / 32768.0f;
	uint32_t pos = (uint32_t)(readTotal % RING_SAMPLES);
	for(int i = 0; i < take; i++)
	{
		const float s = ring[pos] * scale;
		mix[i * 2 + 0] += s;
		mix[i * 2 + 1] += s;
		if(++pos == RING_SAMPLES)
			pos = 0;
	}
	readTotal += (uint64_t)take;
}

void SdlEmulatorAudio::updateSampleRate(int rate)
{
	if(samplerate != rate)
	{
		samplerate = rate;
		FCEUI_Sound(samplerate);
	}
}

void SdlEmulatorAudio::setSampleRate()
{
	FCEUI_Sound(samplerate);
}
