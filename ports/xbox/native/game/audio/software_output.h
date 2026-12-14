#ifndef SSX3_NATIVE_SOFTWARE_OUTPUT_H
#define SSX3_NATIVE_SOFTWARE_OUTPUT_H
#include <stddef.h>
#include <stdint.h>
/* 199930 then 199AF0. The live mixer owns distinct float buses and output;
 * bus effects have already run in their original order. The conversion
 * mutates bus samples just as the source node does. */
int ssx3_native_software_output(float *const buses[],unsigned channels,size_t frames,int16_t *output,size_t output_samples);
#endif
