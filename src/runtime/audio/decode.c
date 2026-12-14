/*
 * ADPCM decoder from the ADPCM-XQ project: https://github.com/dbry/adpcm-xq
 *
 *                        Copyright (c) David Bryant
 *                           All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 *     * Redistributions of source code must retain the above copyright notice,
 *       this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above copyright notice,
 *       this list of conditions and the following disclaimer in the
 *       documentation and/or other materials provided with the distribution.
 *     * Neither the name of Conifer Software nor the names of its contributors
 *       may be used to endorse or promote products derived from this software
 *       without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* ADPCM adapted from pinned xemu vp/adpcm.h / David Bryant (ADPCM-XQ).
 * PCM subset follows prepared xemu APU extraction/fpconv.h, LGPL-2.0-or-later.
 * Bounded port integration is GPL-2.0-or-later; source licenses retained. */
#include "runtime/audio/decode.h"
#include <stdbool.h>

static bool buffers(const uint8_t *input, size_t input_bytes, void *output,
                    size_t output_bytes, size_t alignment)
{
    uintptr_t in = (uintptr_t)input, out = (uintptr_t)output;
    if ((input_bytes && !input) || (output_bytes && !output) ||
        input_bytes > UINTPTR_MAX - in || output_bytes > UINTPTR_MAX - out ||
        out % alignment) return false;
    return !input_bytes || !output_bytes || !(in < out + output_bytes && out < in + input_bytes);
}
static int32_t signed16(const uint8_t *input)
{
    uint32_t value = (uint32_t)input[0] | (uint32_t)input[1] << 8;
    return value >= 0x8000 ? (int32_t)value - 0x10000 : (int32_t)value;
}
enum ssx3_decode_status ssx3_decode_pcm(enum ssx3_pcm_format format, unsigned channels,
    const uint8_t *input, size_t input_bytes, size_t frames, float *output, size_t output_bytes)
{
    if ((format != SSX3_PCM_U8 && format != SSX3_PCM_S16LE) ||
        (channels != 1 && channels != 2)) return SSX3_DECODE_UNSUPPORTED;
    size_t width = format == SSX3_PCM_U8 ? 1 : 2;
    if (frames > SIZE_MAX / channels) return SSX3_DECODE_INVALID;
    size_t samples = frames * channels;
    if (samples > SIZE_MAX / width || samples > SIZE_MAX / sizeof *output ||
        input_bytes != samples * width || output_bytes < samples * sizeof *output ||
        !buffers(input, input_bytes, output, output_bytes, _Alignof(float))) return SSX3_DECODE_INVALID;
    for (size_t i = 0; i < samples; ++i) {
        output[i] = format == SSX3_PCM_U8 ? ((int)input[i] - 128) / 128.0f :
                                         signed16(input + i * 2) / 32768.0f;
    }
    return SSX3_DECODE_OK;
}
static const uint16_t steps[89] = {
7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,
        34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
        157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,
        724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
        3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,
        15289,16818,18500,20350,22385,24623,27086,29794,32767
};
static const int adjustments[8] = {-1,-1,-1,-1,2,4,6,8};
static int16_t nibble(unsigned code, int32_t *predictor, int *index)
{
    int32_t step = steps[*index], delta = step >> 3;
    if (code & 1) delta += step >> 2;
    if (code & 2) delta += step >> 1;
    if (code & 4) delta += step;
    *predictor += code & 8 ? -delta : delta;
    if (*predictor > 32767) *predictor = 32767;
    if (*predictor < -32768) *predictor = -32768;
    *index += adjustments[code & 7];
    if (*index < 0) *index = 0;
    if (*index > 88) *index = 88;
    return (int16_t)*predictor;
}
enum ssx3_decode_status ssx3_decode_xbox_adpcm(unsigned channels,
    const uint8_t *input, size_t input_bytes, int16_t *output, size_t output_bytes)
{
    if (channels != 1 && channels != 2) return SSX3_DECODE_UNSUPPORTED;
    size_t samples = SSX3_ADPCM_BLOCK_FRAMES * channels;
    if (input_bytes != SSX3_ADPCM_CHANNEL_BYTES * channels ||
        output_bytes < samples * sizeof *output ||
        !buffers(input, input_bytes, output, output_bytes, _Alignof(int16_t))) return SSX3_DECODE_INVALID;
    /* Preflight every channel before writing even its predictor sample. */
    for (unsigned channel = 0; channel < channels; ++channel) {
        if (input[channel * 4 + 2] > 88 || input[channel * 4 + 3]) return SSX3_DECODE_INVALID;
    }
    int32_t predictor[2]; int index[2];
    for (unsigned channel = 0; channel < channels; ++channel) {
        predictor[channel] = signed16(input + channel * 4);
        index[channel] = input[channel * 4 + 2];
        output[channel] = (int16_t)predictor[channel];
    }
    const uint8_t *payload = input + channels * 4;
    for (unsigned chunk = 0; chunk < 8; ++chunk) {
        for (unsigned channel = 0; channel < channels; ++channel) {
            for (unsigned byte = 0; byte < 4; ++byte) {
                unsigned code = *payload++;
                size_t frame = 1 + chunk * 8 + byte * 2;
                output[frame * channels + channel] = nibble(code & 15, &predictor[channel], &index[channel]);
                output[(frame + 1) * channels + channel] = nibble(code >> 4, &predictor[channel], &index[channel]);
            }
        }
    }
    return SSX3_DECODE_OK;
}
