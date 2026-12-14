#include "physics/world/surface_properties.h"
#include <errno.h>
#include <stdlib.h>

static const struct ssx3_surface_properties_tuning authored_tuning={.rows={
#include "physics/world/surface_properties_defaults.inc"
}};

void ssx3_surface_properties_tuning_initialize(struct ssx3_surface_properties_tuning *tuning)
{*tuning=authored_tuning;}

int ssx3_surface_properties_cache_open(struct ssx3_surface_properties_cache *cache,
 const struct ssx3_surface_properties_tuning *tuning)
{
 if(!cache||!tuning)return EINVAL;
 if(cache->rows)return EBUSY;
 struct ssx3_surface_properties *rows=malloc(sizeof tuning->rows);
 if(!rows)return ENOMEM;
 /*12BBA0 has no callbacks or externally visible publications between its
  * initial defaults, scalar transfers and19 curve copies. Native fields
  * contain their final values before the owner publishes this allocation. */
 for(unsigned i=0;i<SSX3_SURFACE_PROPERTY_COUNT;i++)rows[i]=tuning->rows[i];
 cache->rows=rows;return 0;
}

void ssx3_surface_properties_cache_close(struct ssx3_surface_properties_cache *cache)
{if(cache){free(cache->rows);cache->rows=NULL;}}
