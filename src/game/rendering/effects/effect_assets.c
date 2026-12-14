#include "rendering/renderer/internal.h"

/* 1B3480 fills this owned selector range with the signed invalid sentinel. */
void ssx3_effect_assets_initialize(struct ssx3_effect_assets *assets)
{
    for (unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++) assets->selectors[i]=-1;
    for (unsigned i=0;i<10;i++) assets->environment_selectors[i]=-1;
}
