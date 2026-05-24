/*
 * stubs.cpp — no-op implementations of Praat's scripting/formula layer
 *
 * Pitch analysis never calls formula evaluation, but Matrix.cpp and
 * Table.cpp include Formula.h and reference these symbols. Providing
 * thin stubs here avoids pulling in sys/Formula.cpp, sys/Interpreter.cpp,
 * and the rest of Praat's scripting engine (~20 000 lines).
 *
 * If any of these are ever called at runtime the build will throw rather
 * than silently misbehave.
 */

#include "../sys/Formula.h"

void Formula_compile (Interpreter, Daata, conststring32, int, bool) {
    Melder_throw (U"Formula evaluation is not compiled into this WASM build.");
}

void Formula_run (integer, integer, Formula_Result*) {
    Melder_throw (U"Formula evaluation is not compiled into this WASM build.");
}
