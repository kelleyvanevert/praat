/*
 * pitch_api.cpp — C++ implementation of the plain-C pitch_api.h interface
 *
 * Bridges between the flat C API and Praat's C++ object model.
 * Only this file (plus stubs.cpp) needs to know about Praat internals.
 */

#include "pitch_api.h"

#include "../fon/Sound_to_Pitch.h"   // Sound_to_Pitch_filteredAc
#include "../fon/Sound.h"            // Sound_createSimple, Sound_extractChannel
#include "../fon/Pitch.h"            // autoPitch, Pitch_Frame
#include "../melder/MelderThread.h"  // MelderThread_debugMultithreading

#include <cstdlib>   // malloc / free
#include <cstring>   // memset

extern "C" {

int praat_pitch_analyse(
    const float* samples,
    int          n_samples,
    double       sample_rate,
    double       pitch_floor,
    double       pitch_ceiling,
    double**     out_times,
    double**     out_hz,
    double**     out_strength)
{
    /*
     * Force single-threaded execution. Praat's MelderThread_run() uses
     * std::thread, which in Emscripten requires SharedArrayBuffer and
     * COOP/COEP response headers — a deployment headache. For audio
     * clips short enough to use for tone practice, single-threaded is
     * fast enough anyway.
     */
    MelderThread_debugMultithreading (false, 1, 0, false);

    try {
        /*
         * Build a Praat Sound object from the raw PCM buffer.
         * Sound_createSimple() sets:
         *   nx  = round(duration * samplingFrequency)
         *   dx  = 1.0 / samplingFrequency
         *   x1  = 0.5 * dx   (centre of first sample)
         *   z[1][1..nx]       (the actual samples, 1-indexed)
         */
        const double duration = n_samples / sample_rate;
        autoSound sound = Sound_createSimple (1, duration, sample_rate);

        if (sound -> nx < n_samples)
            n_samples = (int) sound -> nx;   // truncate if rounding went down

        for (int i = 0; i < n_samples; i ++)
            sound -> z [1] [i + 1] = (double) samples [i];

        /*
         * Default parameters taken directly from
         * foned/SoundAnalysisArea_prefs.h (the values Praat shows in its UI).
         *
         * timeStep = 0.0  →  auto (= periodsPerWindow / pitchFloor / 4)
         */
        autoPitch pitch = Sound_to_Pitch_filteredAc (
            sound.get(),
            0.0,          // timeStep        (0 = automatic)
            pitch_floor,  // pitchFloor       Hz
            pitch_ceiling,// pitchTop         Hz
            15,           // maxnCandidates
            false,        // veryAccurate     (true = Gaussian window, 2x slower)
            0.03,         // attenuationAtTop (Gaussian rolloff at ceiling)
            0.09,         // silenceThreshold (relative amplitude)
            0.50,         // voicingThreshold (AC strength required)
            0.055,        // octaveCost       (penalty for high-f candidates)
            0.35,         // octaveJumpCost   (smoothness across frames)
            0.14          // voicedUnvoicedCost
        );

        const int n_frames = (int) pitch -> nx;

        *out_times    = (double*) malloc ((size_t) n_frames * sizeof (double));
        *out_hz       = (double*) malloc ((size_t) n_frames * sizeof (double));
        *out_strength = (double*) malloc ((size_t) n_frames * sizeof (double));

        if (! *out_times || ! *out_hz || ! *out_strength) {
            free (*out_times);
            free (*out_hz);
            free (*out_strength);
            return -1;
        }

        for (int i = 0; i < n_frames; i ++) {
            /*
             * Frame times: pitch->x1 is the centre of frame 1,
             * pitch->dx is the step between frames (both in seconds).
             * Praat uses 1-based frame indexing internally.
             */
            (*out_times) [i] = pitch -> x1 + i * pitch -> dx;

            const Pitch_Frame frame = & pitch -> frames [i + 1];

            /*
             * After Pitch_pathFinder(), candidate[1] holds the winning path.
             * frequency == 0.0 means the frame is classified as unvoiced/silent.
             */
            (*out_hz)       [i] = frame -> candidates [1]. frequency;
            (*out_strength) [i] = frame -> candidates [1]. strength;
        }

        return n_frames;

    } catch (...) {
        return -1;
    }
}

void pitch_free (double* ptr) {
    free (ptr);
}

} // extern "C"
