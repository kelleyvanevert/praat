/**
 * test_node.mjs — run Praat filtered-AC pitch analysis on a WAV file
 *
 * Usage:
 *   node test_node.mjs <file.wav> [pitchFloor] [pitchCeiling]
 *
 * Example:
 *   node test_node.mjs recording.wav 50 800
 *
 * Requires the compiled pitch.js + pitch.wasm in the same directory.
 * Supports 16-bit or 8-bit PCM WAV files, mono or stereo (mixed to mono).
 */

import { readFileSync } from 'fs';
import { createRequire } from 'module';
import { fileURLToPath } from 'url';
import { dirname, resolve } from 'path';

const __dirname = dirname(fileURLToPath(import.meta.url));
const require = createRequire(import.meta.url);

// ------------------------------------------------------------------ WAV parse

function parseWav(buf) {
    if (buf.toString('ascii', 0, 4) !== 'RIFF') throw new Error('Not a RIFF file');
    if (buf.toString('ascii', 8, 12) !== 'WAVE') throw new Error('Not a WAVE file');

    // Walk chunks
    let offset = 12;
    let fmt = null, dataChunk = null;

    while (offset + 8 <= buf.length) {
        const id   = buf.toString('ascii', offset, offset + 4);
        const size = buf.readUInt32LE(offset + 4);
        const body = buf.slice(offset + 8, offset + 8 + size);
        offset += 8 + size + (size & 1);   // chunks are word-aligned

        if (id === 'fmt ') {
            const audioFormat = body.readUInt16LE(0);
            if (audioFormat !== 1) throw new Error(`Only PCM WAV supported (format ${audioFormat})`);
            fmt = {
                channels:      body.readUInt16LE(2),
                sampleRate:    body.readUInt32LE(4),
                bitsPerSample: body.readUInt16LE(14),
            };
        } else if (id === 'data') {
            dataChunk = body;
        }
        if (fmt && dataChunk) break;
    }

    if (!fmt)       throw new Error('No fmt chunk found');
    if (!dataChunk) throw new Error('No data chunk found');

    const { channels, sampleRate, bitsPerSample } = fmt;
    const bytesPerSample = bitsPerSample >> 3;
    const nFrames = Math.floor(dataChunk.length / (bytesPerSample * channels));

    // Mix to mono float32 [-1, 1]
    const samples = new Float32Array(nFrames);
    const scale = bitsPerSample === 16 ? 1 / 32768 : 1 / 128;
    for (let i = 0; i < nFrames; i++) {
        let sum = 0;
        for (let c = 0; c < channels; c++) {
            const byte = (i * channels + c) * bytesPerSample;
            sum += bitsPerSample === 16 ? dataChunk.readInt16LE(byte)
                                        : dataChunk.readInt8(byte);
        }
        samples[i] = (sum / channels) * scale;
    }

    return { sampleRate, samples };
}

// ------------------------------------------------------------------ main

async function main() {
    const wavPath    = process.argv[2];
    const pitchFloor = parseFloat(process.argv[3] ?? '50');
    const pitchCeil  = parseFloat(process.argv[4] ?? '800');

    if (!wavPath) {
        console.error('Usage: node test_node.mjs <file.wav> [pitchFloor] [pitchCeiling]');
        process.exit(1);
    }

    // Parse WAV
    console.log(`Reading ${wavPath} …`);
    const { sampleRate, samples } = parseWav(readFileSync(wavPath));
    console.log(`  ${samples.length} samples @ ${sampleRate} Hz  (${(samples.length / sampleRate).toFixed(3)} s)`);

    // Load WASM module
    console.log('Loading pitch.wasm …');
    const PraatPitch = require(resolve(__dirname, 'pitch.js'));
    const M = await PraatPitch();
    console.log('  Module ready.\n');

    // ---- Copy samples into WASM heap ----------------------------------------
    const samplesPtr = M._malloc(samples.length * 4);   // float32 = 4 bytes
    M.HEAPF32.set(samples, samplesPtr >>> 2);           // >>> 2 = divide by 4

    // Allocate three 4-byte slots to receive the output pointer values
    const pTimes    = M._malloc(4);
    const pHz       = M._malloc(4);
    const pStrength = M._malloc(4);

    // ---- Call the analysis --------------------------------------------------
    const nFrames = M._praat_pitch_analyse(
        samplesPtr, samples.length, sampleRate,
        pitchFloor, pitchCeil,
        pTimes, pHz, pStrength
    );

    if (nFrames < 0) {
        console.error('praat_pitch_analyse returned an error.');
        process.exit(1);
    }

    // ---- Read back the allocated arrays -------------------------------------
    // The slots contain 32-bit WASM pointers; read them as unsigned ints
    const timesPtr    = M.HEAPU32[pTimes    >>> 2];
    const hzPtr       = M.HEAPU32[pHz       >>> 2];
    const strengthPtr = M.HEAPU32[pStrength >>> 2];

    // HEAPF64: each double is 8 bytes, so index = byteAddress >>> 3
    const times    = Array.from(M.HEAPF64.subarray(timesPtr    >>> 3, (timesPtr    >>> 3) + nFrames));
    const hz       = Array.from(M.HEAPF64.subarray(hzPtr       >>> 3, (hzPtr       >>> 3) + nFrames));
    const strength = Array.from(M.HEAPF64.subarray(strengthPtr >>> 3, (strengthPtr >>> 3) + nFrames));

    // ---- Print results -------------------------------------------------------
    console.log(`Pitch analysis: ${nFrames} frames`);
    console.log(`${'Time (s)'.padEnd(10)} ${'Hz'.padEnd(10)} Strength`);
    console.log('─'.repeat(32));

    for (let i = 0; i < nFrames; i++) {
        const voiced = hz[i] > 0;
        console.log(
            `${times[i].toFixed(3).padStart(8)}   ` +
            `${(voiced ? hz[i].toFixed(1) : '(unvoiced)').padEnd(10)}  ` +
            `${strength[i].toFixed(3)}`
        );
    }

    const voiced = hz.filter(f => f > 0);
    if (voiced.length > 0) {
        const mean = voiced.reduce((a, b) => a + b, 0) / voiced.length;
        const min  = Math.min(...voiced);
        const max  = Math.max(...voiced);
        console.log('\n─'.repeat(32));
        console.log(`Voiced frames: ${voiced.length} / ${nFrames}`);
        console.log(`Pitch range:   ${min.toFixed(1)} – ${max.toFixed(1)} Hz  (mean ${mean.toFixed(1)} Hz)`);
    } else {
        console.log('\nNo voiced frames detected.');
    }

    // ---- Free ---------------------------------------------------------------
    M._pitch_free(timesPtr);
    M._pitch_free(hzPtr);
    M._pitch_free(strengthPtr);
    M._free(pTimes);
    M._free(pHz);
    M._free(pStrength);
    M._free(samplesPtr);
}

main().catch(err => { console.error(err); process.exit(1); });
