# Makefile — Emscripten/WebAssembly build of Praat's filtered-AC pitch detector
#
# Prerequisites
#   emsdk installed and activated: https://emscripten.org/docs/getting_started/downloads.html
#   Then: source /path/to/emsdk/emsdk_env.sh
#
# Usage
#   make          — builds pitch.js + pitch.wasm
#   make clean    — removes build artefacts

PRAAT := ..
EMCC  := emcc

# ---------------------------------------------------------------------------
# Compiler flags
# ---------------------------------------------------------------------------

# -DUNIX:  melder_files.cpp and several other files gate POSIX code behind
#          `#if defined (UNIX)`.  Without this, those blocks are skipped and
#          the #else branches contain Windows API calls or #error.
#          Emscripten's sysroot provides all the POSIX APIs these blocks use.
#
# -Dlinux: MelderThread.cpp has its own dispatch:
#          (macintosh / _WIN32 / linux / #error) with no WASM branch.
#          -Dlinux takes the Linux path, which is correct for WASM.
CXXFLAGS := \
    -std=c++17 \
    -O2 \
    -DNO_GRAPHICS \
    -DNO_GUI \
    -DUNIX \
    -Dlinux \
    -I$(PRAAT)/melder \
    -I$(PRAAT)/sys \
    -I$(PRAAT)/fon \
    -I$(PRAAT)/dwsys \
    -I$(PRAAT)/dwtools \
    -I$(PRAAT)/stat \
    -I$(PRAAT)/kar \
    -I$(PRAAT)/external/clapack \
    -I$(PRAAT)/external/gsl \
    -I$(PRAAT)

# Single-threaded WASM — no SharedArrayBuffer / COOP-COEP headers required.
# MelderThread_debugMultithreading(false,...) in pitch_api.cpp forces the
# parallel-frame loop to run sequentially.
# For multi-threaded WASM swap these flags for:
#   -sUSE_PTHREADS=1 -sPTHREAD_POOL_SIZE=4
# and remove the MelderThread_debugMultithreading() call in pitch_api.cpp.
WASM_FLAGS := \
    -sWASM=1 \
    -sNO_EXIT_RUNTIME=1 \
    -sALLOW_MEMORY_GROWTH=1 \
    -sMODULARIZE=1 \
    -sEXPORT_NAME=PraatPitch \
    -sEXPORTED_FUNCTIONS='["_praat_pitch_analyse","_pitch_free","_malloc","_free"]' \
    -sEXPORTED_RUNTIME_METHODS='["ccall","cwrap","HEAPF32","HEAPF64","HEAP32","HEAPU32"]' \
    --no-entry

# ---------------------------------------------------------------------------
# Source files
# ---------------------------------------------------------------------------

M := $(PRAAT)/melder
S := $(PRAAT)/sys
F := $(PRAAT)/fon
D := $(PRAAT)/dwsys
T := $(PRAAT)/stat
K := $(PRAAT)/kar

# --- Our wrapper + scripting stubs ---
LOCAL_SRCS := \
    pitch_api.cpp \
    stubs.cpp

# --- melder/ : math, memory, strings, threading, I/O primitives ---
# Excluded: melder_audio.cpp  melder_audiofiles.cpp  melder_play.cpp
#           (platform audio output not needed)
#           NUMlinprog.cpp  (linear programming, not needed)
MELDER_SRCS := \
    $(M)/MAT.cpp \
    $(M)/MelderCat.cpp \
    $(M)/MelderFile.cpp \
    $(M)/MelderReadText.cpp \
    $(M)/MelderString.cpp \
    $(M)/MelderThread.cpp \
    $(M)/NUM.cpp \
    $(M)/NUMear.cpp \
    $(M)/NUMfilter.cpp \
    $(M)/NUMinterpol.cpp \
    $(M)/NUMmath.cpp \
    $(M)/NUMmetrics.cpp \
    $(M)/NUMrandom.cpp \
    $(M)/NUMspecfunc.cpp \
    $(M)/STR.cpp \
    $(M)/STRVEC.cpp \
    $(M)/VEC.cpp \
    $(M)/abcio.cpp \
    $(M)/complex.cpp \
    $(M)/melder.cpp \
    $(M)/melder_alloc.cpp \
    $(M)/melder_app.cpp \
    $(M)/melder_atof.cpp \
    $(M)/melder_casual.cpp \
    $(M)/melder_colour.cpp \
    $(M)/melder_console.cpp \
    $(M)/melder_debug.cpp \
    $(M)/melder_error.cpp \
    $(M)/melder_files.cpp \
    $(M)/melder_ftoa.cpp \
    $(M)/melder_info.cpp \
    $(M)/melder_progress.cpp \
    $(M)/melder_quantity.cpp \
    $(M)/melder_search.cpp \
    $(M)/melder_sort.cpp \
    $(M)/melder_str32.cpp \
    $(M)/melder_sysenv.cpp \
    $(M)/melder_tensorio.cpp \
    $(M)/melder_textencoding.cpp \
    $(M)/melder_time.cpp \
    $(M)/melder_trust.cpp \
    $(M)/melder_warning.cpp \
    $(M)/regularExp.cpp

# --- kar/ : Unicode / IPA character tables (needed by Graphics.h → longchar.h) ---
KAR_SRCS := \
    $(K)/longchar.cpp \
    $(K)/wctype_portable.cpp

# --- sys/ : object model base classes + Graphics stubs ---
# With -DNO_GRAPHICS the Graphics_*.cpp files compile to nearly empty stubs,
# but we include them so their symbols are defined when Pitch/Matrix draw
# methods reference Graphics_line() etc. at link time.
# Excluded: all Gui*.cpp, Editor*.cpp, Interpreter.cpp, Formula.cpp,
#           praat*.cpp (scripting engine — not needed for pitch analysis)
SYS_SRCS := \
    $(S)/Thing.cpp \
    $(S)/Data.cpp \
    $(S)/Simple.cpp \
    $(S)/Collection.cpp \
    $(S)/Strings.cpp \
    $(S)/machine.cpp \
    $(S)/Graphics.cpp \
    $(S)/Graphics_colour.cpp \
    $(S)/Graphics_grey.cpp \
    $(S)/Graphics_linesAndAreas.cpp \
    $(S)/Graphics_record.cpp \
    $(S)/Graphics_text.cpp \
    $(S)/Graphics_utils.cpp

# --- fon/ : core signal-processing objects ---
# Sound → Vector → Matrix → SampledXY → Sampled → Function (class hierarchy)
# Spectrum and Pitch are parallel Sampled subclasses.
# Sound_and_Spectrum provides FFT-based Sound↔Spectrum conversion.
# Sound_to_Pitch is the pitch analysis itself.
FON_SRCS := \
    $(F)/Function.cpp \
    $(F)/Sampled.cpp \
    $(F)/SampledXY.cpp \
    $(F)/Matrix.cpp \
    $(F)/Vector.cpp \
    $(F)/Sound.cpp \
    $(F)/Spectrum.cpp \
    $(F)/Pitch.cpp \
    $(F)/Sound_and_Spectrum.cpp \
    $(F)/Sound_to_Pitch.cpp

E := $(PRAAT)/external/clapack

# --- external/clapack/ : bundled CLAPACK (C LAPACK) implementation ---
# NUMlapack.h wraps these as static-inline functions called from NUM2.cpp.
# Dead-code elimination will drop the ~150 k lines we don't actually call.
CLAPACK_SRCS := \
    $(E)/blas.cpp \
    $(E)/lapack.cpp \
    $(E)/lapack_dg.cpp \
    $(E)/lapack_dlaq.cpp \
    $(E)/lapack_dlar.cpp \
    $(E)/lapack_ds.cpp \
    $(E)/lapack_dt.cpp

# --- dwsys/ : FFT and numerical utilities ---
# NUM2.cpp is referenced by many fon/ files for helper math.
# NUMFourier.cpp provides NUMfft_forward / NUMfft_backward.
DWSYS_SRCS := \
    $(D)/NUMFourier.cpp \
    $(D)/NUM2.cpp

# --- stat/ : Table and TableOfReal ---
# Matrix.h includes Table.h and TableOfReal.h; their .cpp files are needed
# to avoid undefined-symbol errors for Matrix methods that convert to/from
# these types (even though we never call those methods in pitch analysis).
#
# NOTE: Table.cpp includes dwtools/SSCP.h and calls SSCP functions in some
# methods. If you hit undefined-symbol errors for SSCP_* symbols, either:
#   (a) add dwtools/SSCP.cpp and its dependencies to this Makefile, or
#   (b) provide additional stubs in stubs.cpp for the specific symbols.
# The SSCP code path is never reached during pitch analysis.
STAT_SRCS := \
    $(T)/Table.cpp \
    $(T)/TableOfReal.cpp

SOURCES := \
    $(LOCAL_SRCS) \
    $(MELDER_SRCS) \
    $(KAR_SRCS) \
    $(SYS_SRCS) \
    $(FON_SRCS) \
    $(CLAPACK_SRCS) \
    $(DWSYS_SRCS) \
    $(STAT_SRCS)

# ---------------------------------------------------------------------------
# Build targets
# ---------------------------------------------------------------------------

all: pitch.js

pitch.js: $(SOURCES) pitch_api.h
	$(EMCC) $(CXXFLAGS) $(WASM_FLAGS) $(SOURCES) -o pitch.js

clean:
	rm -f pitch.js pitch.wasm

# ---------------------------------------------------------------------------
# Known issues and one required source patch
# ---------------------------------------------------------------------------
#
# 1. SSCP symbols (may be needed)
#    If the linker complains about missing SSCP_* symbols after Table.cpp
#    is compiled, see the STAT_SRCS comment above.
#
# 3. melder_sysenv.cpp / melder_files.cpp
#    These have some platform-specific file-system calls. They compile
#    under Emscripten but the resulting functions are no-ops or use
#    Emscripten's virtual FS. That's fine — we never open files.
