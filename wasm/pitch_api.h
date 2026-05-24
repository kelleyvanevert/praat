/*
 * pitch_api.h — plain-C interface to Praat's filtered-autocorrelation pitch detector
 *
 * This is the only header a JavaScript/WASM caller needs to know about.
 * All Praat internals are hidden behind it.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Run Praat's filtered-autocorrelation pitch analysis on a mono PCM buffer.
 *
 * Parameters
 *   samples        float32 array, values in [-1, 1], mono
 *   n_samples      number of samples
 *   sample_rate    Hz (e.g. 44100.0)
 *   pitch_floor    lower search bound in Hz  (Praat default: 50 Hz)
 *   pitch_ceiling  upper search bound in Hz  (Praat default: 800 Hz)
 *
 * Outputs (caller must free with pitch_free())
 *   out_times      array of n_frames doubles: centre time of each analysis frame (seconds)
 *   out_hz         array of n_frames doubles: best pitch in Hz, 0.0 means unvoiced/silence
 *   out_strength   array of n_frames doubles: voicing strength in [0, 1]
 *
 * Returns the number of frames on success, -1 on error.
 *
 * Typical usage from JS via Emscripten ccall / cwrap:
 *   const nFrames = Module.ccall('praat_pitch_analyse', 'number',
 *     ['number','number','number','number','number','number','number','number'],
 *     [samplesPtr, nSamples, sampleRate, 50, 800, timesPtr, hzPtr, strengthPtr]);
 */
int praat_pitch_analyse(
    const float* samples,
    int          n_samples,
    double       sample_rate,
    double       pitch_floor,
    double       pitch_ceiling,
    double**     out_times,
    double**     out_hz,
    double**     out_strength
);

/* Free any of the three output arrays allocated by praat_pitch_analyse(). */
void pitch_free(double* ptr);

#ifdef __cplusplus
}
#endif
