#ifndef SSX3_NATIVE_FE_RIDER_BIO_H
#define SSX3_NATIVE_FE_RIDER_BIO_H
#include <stdint.h>
struct ssx3_fe_rider_bio;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_rider_bio_construct(struct ssx3_fe_rider_bio **,struct ssx3_native_first_state *,uint8_t,int *);
int ssx3_fe_rider_bio_close(struct ssx3_fe_rider_bio **,int *);
struct ssx3_ui_context *ssx3_fe_rider_bio_ui(struct ssx3_fe_rider_bio *);
#endif
