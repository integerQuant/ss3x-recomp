#ifndef SSX3_NATIVE_GRID_RECORD16_H
#define SSX3_NATIVE_GRID_RECORD16_H
#include <stddef.h>
struct ssx3_grid_metadata_parent;
/* Native owner of the kind-16 group payload. The parent keeps its distinct
 * decoded body and any live object references after this group slot retires. */
struct ssx3_grid_record16 {unsigned char *bytes;size_t size;int error;unsigned attempted,ready;};
int ssx3_grid_record16_open(struct ssx3_grid_record16 *,struct ssx3_grid_metadata_parent *,unsigned,const void *,size_t);
void ssx3_grid_record16_close(struct ssx3_grid_record16 *);
#endif
