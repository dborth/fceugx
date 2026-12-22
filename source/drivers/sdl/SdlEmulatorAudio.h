/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorAudio.h
 *
 * EmulatorAudioDriver implementation for Linux: the FCEUX core's audio goes into a
 * ring buffer that SdlAudioDriver's mixer reads.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include "../EmulatorAudioDriver.h"
#include "../Mutex.h"

//! Linux in-game emulator audio path - the fast path FCEUX's core feeds every emulated frame.
//!
//! playSound() writes mono samples into a ring ahead of the read position, and SdlAudioDriver's
//! mixer, on SDL's audio thread, takes them out again with mixInto() and plays them on both
//! channels. Unlike the console backends, which have to work out how much is queued from the
//! samples their hardware says it has played, the queue depth here is exact: it is what has been
//! written less what has been read.
//!
//! The emulated frame rate and the output clock never agree exactly, so playSound() steers the
//! queue to a safe band by resampling what it writes by up to 1.5%: the same state machine, with
//! the same watermarks (a 512 sample chunk is ~10.7 ms at 48 kHz), as the Wii U and Switch.
//!\ingroup grp_sdl
class SdlEmulatorAudio : public EmulatorAudioDriver
{
	public:
		SdlEmulatorAudio();
		~SdlEmulatorAudio() override;
		void init() override;
		void resetAudio() override;
		void stopAudio() override;
		//! Emulation is running: playback starts as soon as enough is queued (playSound())
		void startAudio();
		void playSound(const int32_t* buffer, int samples) override;
		void updateSampleRate(int rate) override;
		void setSampleRate() override;

		//! Audio thread: adds up to `frames` queued samples to a stereo (interleaved) float mix buffer, scaled
		//! to +-1.0. Stops playing, and waits for the queue to refill, if it would run dry.
		void mixInto(float * mix, int frames);

		static constexpr uint32_t RING_SAMPLES = 16384;
	private:
		static constexpr uint32_t CHUNK_SAMPLES = 512;
		static constexpr uint32_t LOW_WATER = 4 * CHUNK_SAMPLES;      // below this we risk starving: stretch
		static constexpr uint32_t LOW_RELEASE = 6 * CHUNK_SAMPLES;    // keep stretching until back up to here
		static constexpr uint32_t HIGH_RELEASE = 6 * CHUNK_SAMPLES;   // keep compressing until back down to here
		static constexpr uint32_t HIGH_WATER = 8 * CHUNK_SAMPLES;     // above this latency is building: compress
		static constexpr uint32_t CRITICAL = 2 * CHUNK_SAMPLES;       // nearly dry: stretch harder
		static constexpr uint32_t HIGH_CRITICAL = 11 * CHUNK_SAMPLES; // nearly full: compress harder
		static constexpr uint32_t MAX_QUEUED = 12 * CHUNK_SAMPLES;    // fast-forward: drop what doesn't fit
		static constexpr uint32_t START_LEVEL = 6 * CHUNK_SAMPLES;    // buffered before (re)starting playback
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

		//! Picks the resample step for this frame's samples from the queue depth. Lock held.
		uint32_t selectResampleStep(uint32_t queued);

		Mutex lock;                      //!< guards everything below: held briefly by the emulation thread and the audio thread
		int16_t ring[RING_SAMPLES];
		uint64_t writtenTotal = 0;       //!< samples written since resetAudio()
		uint64_t readTotal = 0;          //!< samples the mixer has taken since then
		bool playing = false;            //!< the mixer is draining the ring
		bool enabled = false;            //!< emulation is running: playback may run
		int samplerate = 48000;

		// Only touched by playSound() (the emulation thread)
		RateState rateState = RATE_STATE_NEUTRAL;
		int64_t resamplePos = 0;  // 16.16 position of the next output sample in the next input buffer
		int16_t lastSample = 0;   // final input sample of the previous buffer (interpolation continuity)
};
