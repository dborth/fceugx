/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorAudio.h
 *
 * EmulatorAudioDriver implementation for the Switch: the FCEUX core's audio
 * goes into a looping ring buffer played by one mono audren voice.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include "../EmulatorAudioDriver.h"

class Mutex;

//! Switch in-game emulator audio path - the fast path FCEUX's core feeds every emulated frame.
//!
//! One looping wave buffer (the ring) is played by a mono audren voice, and playSound() writes
//! ahead of the play position. How much is queued is the number of samples written less the
//! number audren reports it has played, so it follows the audio clock, not the CPU's.
//! NxAudioDriver gives this class its renderer, voice and ring memory (attach()) and calls
//! onFrame() from its audio thread once per renderer frame.
//!\ingroup grp_nx
class NxEmulatorAudio : public EmulatorAudioDriver
{
	public:
		NxEmulatorAudio();
		~NxEmulatorAudio() override;

		//! Called by NxAudioDriver before init(): the renderer's driver (an opaque LibnxAudioDriver),
		//! the lock that guards it, the audren voice to use and the page-aligned memory for the ring
		//! (RING_SAMPLES samples, in the audio memory pool)
		void attach(void * audrvDriver, Mutex * audrvLock, int voiceId, int16_t * ringMemory);
		void init() override;
		void resetAudio() override;
		void stopAudio() override;
		void startVoice();
		void playSound(const int32_t* buffer, int samples) override;
		void updateSampleRate(int rate) override;
		void setSampleRate() override;
		//! Releases the voice
		void shutdown();
		//! Audio thread, once per renderer frame (5 ms), with the audio lock held: retires what has
		//! been played and stops the voice if the queue is about to run dry.
		void onFrame();

		//! The ring: a multiple of audren's page size is needed for its memory, not for its length
		static constexpr uint32_t RING_SAMPLES = 8192;

	private:
		bool prepareVoice();   // audio lock held
		void applyPlayed();    // audio lock held

		void * driver = nullptr;
		Mutex * lock = nullptr;
		int voiceId = -1;
		int16_t * ring = nullptr;
		bool ready = false;

		// Unit for the thresholds below: a 512-sample chunk (~10.7ms at 48kHz), as on Wii U
		static constexpr uint32_t CHUNK_SAMPLES = 512;
		static constexpr uint32_t LOW_WATER = 4 * CHUNK_SAMPLES;      // below this we risk starving: stretch
		static constexpr uint32_t LOW_RELEASE = 6 * CHUNK_SAMPLES;    // keep stretching until back up to here
		static constexpr uint32_t HIGH_RELEASE = 6 * CHUNK_SAMPLES;   // keep compressing until back down to here
		static constexpr uint32_t HIGH_WATER = 8 * CHUNK_SAMPLES;     // above this latency is building: compress
		static constexpr uint32_t CRITICAL = 2 * CHUNK_SAMPLES;       // nearly dry: stretch harder
		static constexpr uint32_t HIGH_CRITICAL = 11 * CHUNK_SAMPLES; // nearly full: compress harder
		static constexpr uint32_t MAX_QUEUED = 12 * CHUNK_SAMPLES;    // fast-forward: drop what doesn't fit
		static constexpr uint32_t START_LEVEL = 6 * CHUNK_SAMPLES;    // buffered before (re)starting the voice
		static constexpr uint32_t MIN_QUEUED = 720;                   // three renderer frames: below this, stop rather than starve

		// Resample step: input samples consumed per output sample, 16.16.
		// Above 1.0 emits fewer samples (drains the queue), below 1.0 more.
		static constexpr uint32_t STEP_NEUTRAL = 0x10000;
		static constexpr uint32_t STEP_DRAIN = 65864;           // 1.005
		static constexpr uint32_t STEP_FILL = 65208;            // 0.995
		static constexpr uint32_t STEP_EMERGENCY_DRAIN = 66519; // 1.015
		static constexpr uint32_t STEP_EMERGENCY_FILL = 64553;  // 0.985
		enum RateState
		{
			RATE_STATE_NEUTRAL,
			RATE_STATE_DRAINING, // compressing to shrink an over-full queue
			RATE_STATE_FILLING   // stretching to grow an under-full queue
		};
		//! Picks the resample step for this frame's samples from the queue depth.
		uint32_t selectResampleStep(uint32_t queued);

		// All guarded by the audio lock
		uint32_t writePos = 0;           // next ring slot to write
		uint64_t writtenTotal = 0;       // samples written since resetAudio()
		uint64_t playedTotal = 0;        // samples audren has played since then
		uint32_t lastPlayedCount = 0;    // audren's own count at the last look
		bool resyncPlayed = true;        // the voice was (re)started: take the next count as the new base
		bool voiceRunning = false;       // the voice is playing (not paused)
		bool enabled = false;            // emulation is running: the voice may run

		int samplerate = 0;
		// Only touched by playSound() (the emulation thread)
		RateState rateState = RATE_STATE_NEUTRAL;
		int64_t resamplePos = 0;  // 16.16 position of the next output sample in the next input buffer
		int16_t lastSample = 0;   // final input sample of the previous buffer (interpolation continuity)
};
