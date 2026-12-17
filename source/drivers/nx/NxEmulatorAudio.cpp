/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorAudio.cpp
 ***************************************************************************/
#include "NxSwitch.h"
#include <string.h>
#include "NxEmulatorAudio.h"
#include "../Platform.h"
#include "../Mutex.h"
// Declared here rather than by including the core's driver.h: its u8..u64 typedefs clash with libnx's
void FCEUI_Sound(int Rate);
extern int turbomode;

namespace
{
	inline bool isForeground() { return platform->getStatus() == Status::Running; }
}

NxEmulatorAudio::NxEmulatorAudio() {}

NxEmulatorAudio::~NxEmulatorAudio()
{
	shutdown();
}

void NxEmulatorAudio::attach(void * audrvDriver, Mutex * audrvLock, int voice, int16_t * ringMemory)
{
	driver = audrvDriver;
	lock = audrvLock;
	voiceId = voice;
	ring = ringMemory;
}

void NxEmulatorAudio::init()
{
	samplerate = 48000;
	if(!driver || !lock || !ring)
		return;

	MutexLock guard(*lock);
	ready = prepareVoice();
}

// (Re)creates the voice, with the ring as one looping wave buffer, left paused: it is unpaused
// when enough is queued, and paused again if the queue runs dry. Pausing rather than stopping
// keeps the play position, so the ring's read position is always the write position less what
// is queued. It must not play before then: nothing counts those samples, and the read position
// would stay ahead of where we think it is until the voice is made again.
bool NxEmulatorAudio::prepareVoice()
{
	LibnxAudioDriver * d = static_cast<LibnxAudioDriver *>(driver);

	if(!audrvVoiceInit(d, voiceId, 1, PcmFormat_Int16, 48000))
		return false;

	audrvVoiceSetDestinationMix(d, voiceId, AUDREN_FINAL_MIX_ID);
	// Mono, equally on both outputs
	audrvVoiceSetMixFactor(d, voiceId, 1.0f, 0, 0);
	audrvVoiceSetMixFactor(d, voiceId, 1.0f, 0, 1);
	audrvVoiceSetVolume(d, voiceId, 1.0f);

	static AudioDriverWaveBuf waveBuf;
	memset(&waveBuf, 0, sizeof(waveBuf));
	waveBuf.data_raw = ring;
	waveBuf.size = (u64)RING_SAMPLES * sizeof(int16_t);
	waveBuf.start_sample_offset = 0;
	waveBuf.end_sample_offset = RING_SAMPLES;
	waveBuf.is_looping = true;

	if(!audrvVoiceAddWaveBuf(d, voiceId, &waveBuf))
		return false;

	// Not audrvVoiceStart(): that is audrvVoiceSetPaused(false)
	audrvVoiceSetPaused(d, voiceId, true);

	voiceRunning = false;
	resyncPlayed = true;
	return true;
}

void NxEmulatorAudio::shutdown()
{
	if(!ready || !driver || !lock)
		return;

	MutexLock guard(*lock);
	audrvVoiceDrop(static_cast<LibnxAudioDriver *>(driver), voiceId);
	ready = false;
	voiceRunning = false;
}

void NxEmulatorAudio::resetAudio()
{
	// Called when loading a new game - wipe any stale buffered audio so playback
	// doesn't open with leftovers from whatever was running before.
	if(!ready)
		return;

	MutexLock guard(*lock);

	memset(ring, 0, RING_SAMPLES * sizeof(int16_t));
	armDCacheFlush(ring, RING_SAMPLES * sizeof(int16_t));

	writePos = 0;
	writtenTotal = 0;
	playedTotal = 0;
	rateState = RATE_STATE_NEUTRAL;
	resamplePos = 0;
	lastSample = 0;

	// The ring is played from the start again
	ready = prepareVoice();
}

void NxEmulatorAudio::stopAudio()
{
	if(!ready)
		return;

	MutexLock guard(*lock);
	enabled = false;
	audrvVoiceSetPaused(static_cast<LibnxAudioDriver *>(driver), voiceId, true);
	voiceRunning = false;
}

void NxEmulatorAudio::startVoice()
{
	if(!ready)
		return;

	// Emulation is running: the voice starts as soon as enough is queued (playSound())
	MutexLock guard(*lock);
	enabled = true;
}

/****************************************************************************
 * selectResampleStep
 *
 * Dynamic-rate control with discrete states and hysteresis, expressed as a
 * resample step because FCEUX has no cheap way to change its output rate
 * mid-stream.
 ***************************************************************************/
uint32_t NxEmulatorAudio::selectResampleStep(uint32_t queued)
{
	// Steer only while the voice is actually draining the queue, and never
	// in fast-forward, where overflow is dropped instead.
	if(!voiceRunning || turbomode)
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

// Brings playedTotal up to what audren says it has played. Audio lock held.
void NxEmulatorAudio::applyPlayed()
{
	const u32 count = audrvVoiceGetPlayedSampleCount(static_cast<LibnxAudioDriver *>(driver), voiceId);

	if(resyncPlayed)
	{
		// The count restarts from zero when the voice is made again, and audren shows that a frame later
		lastPlayedCount = count;
		resyncPlayed = false;
		return;
	}

	playedTotal += (u32)(count - lastPlayedCount); // unsigned: wraps correctly
	lastPlayedCount = count;
}

void NxEmulatorAudio::playSound(const int32_t* buffer, int count)
{
	if(!ready || count <= 0 || !isForeground())
		return;

	MutexLock guard(*lock);

	// audren got past the last sample written (it ran dry before the pause took effect):
	// carry on writing from where it is now
	if(playedTotal > writtenTotal)
	{
		writtenTotal = playedTotal;
		writePos = (uint32_t)(playedTotal % RING_SAMPLES);
	}

	const uint64_t queued64 = writtenTotal - playedTotal;
	const uint32_t queued = (queued64 > RING_SAMPLES) ? RING_SAMPLES : (uint32_t)queued64;
	const uint32_t step = selectResampleStep(queued);

	// Room left before the queue is full - never overwrite samples audren hasn't
	// played yet, and drop the overflow rather than block the emulation thread.
	const uint32_t avail = (queued < MAX_QUEUED) ? (MAX_QUEUED - queued) : 0;
	if(avail == 0)
		return;

	// Resample straight into the ring. Output sample k sits at 16.16
	// position resamplePos + k*step in the input, where index -1 is the
	// previous buffer's last sample, and is linearly interpolated. At the
	// neutral step every position is a whole number, so this is an exact
	// copy of the input.
	const uint32_t startPos = writePos;
	uint32_t pos = startPos;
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

	if(written == 0)
		return;

	const uint32_t firstRun = (written < RING_SAMPLES - startPos) ? written : (RING_SAMPLES - startPos);
	armDCacheFlush(&ring[startPos], firstRun * sizeof(int16_t));
	if(written > firstRun)
		armDCacheFlush(&ring[0], (written - firstRun) * sizeof(int16_t));

	writePos = pos;
	writtenTotal += written;

	const uint64_t total = writtenTotal - playedTotal;
	if(enabled && !voiceRunning && total >= START_LEVEL)
	{
		audrvVoiceSetPaused(static_cast<LibnxAudioDriver *>(driver), voiceId, false);
		voiceRunning = true;
	}
}

void NxEmulatorAudio::onFrame()
{
	if(!ready)
		return;

	LibnxAudioDriver * d = static_cast<LibnxAudioDriver *>(driver);

	if(voiceRunning)
		applyPlayed();

	if(!voiceRunning)
		return;

	if(!isForeground())
	{
		// Lost the foreground - stop driving the voice rather than playing in the background
		audrvVoiceSetPaused(d, voiceId, true);
		voiceRunning = false;
		return;
	}

	const uint64_t queued = (writtenTotal > playedTotal) ? (writtenTotal - playedTotal) : 0;
	if(queued < MIN_QUEUED)
	{
		// Starving - pause outright rather than let audren loop over stale ring content.
		// playSound() unpauses it again once START_LEVEL is buffered back up.
		audrvVoiceSetPaused(d, voiceId, true);
		voiceRunning = false;
	}
}

void NxEmulatorAudio::updateSampleRate(int rate)
{
	if(samplerate != rate)
	{
		samplerate = rate;
		FCEUI_Sound(samplerate);
	}
}

void NxEmulatorAudio::setSampleRate()
{
	FCEUI_Sound(samplerate);
}
