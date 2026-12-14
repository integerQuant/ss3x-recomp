#ifndef SSX3_NATIVE_MOVIE_FRAMES_H
#define SSX3_NATIVE_MOVIE_FRAMES_H
#include <stddef.h>
#include <stdint.h>
/* The decoder owns Y, Cb and Cr planes (in that order) until the presenter
 * finishes the direct YUV420-to-RGBA copy. */
struct ssx3_native_movie_input {
 const uint8_t *plane[3];
 size_t plane_bytes[3];
 uint32_t width, height;
};
struct ssx3_native_movie_image {
 uint8_t *pixels;
 size_t row_bytes, allocation_bytes;
 uint32_t width, height;
};
struct ssx3_native_movie_frames {
 struct ssx3_native_movie_image images[2];
 unsigned selected;
};
enum ssx3_movie_frame_result { SSX3_MOVIE_FRAME_OK, SSX3_MOVIE_FRAME_ARGUMENT,
 SSX3_MOVIE_FRAME_RESOURCE, SSX3_MOVIE_FRAME_UNSUPPORTED };
/* Open requires a zero-initialized owner. The presenter owns both images until
 * its texture and queued consumers are retired. Upload copies the selected
 * bank to native staging before that bank can be reused. */
enum ssx3_movie_frame_result ssx3_native_movie_frames_open(struct ssx3_native_movie_frames *,uint32_t,uint32_t);
void ssx3_native_movie_frames_close(struct ssx3_native_movie_frames *);
/* 171700 selects the other bank before copying. Invalid input leaves pixels
 * untouched; the selected bank still changes as in 171700. */
enum ssx3_movie_frame_result ssx3_native_movie_frames_write(struct ssx3_native_movie_frames *,
 const struct ssx3_native_movie_input *,const struct ssx3_native_movie_image **selected);
#endif
