#ifndef TAPESISTER_REAPER_PREVIEW_MOSAIC_H
#define TAPESISTER_REAPER_PREVIEW_MOSAIC_H
#include "tapesister/reaper_preview.h"
#include "tapesister/mosaic.h"
/* Return a fully owned, stopped scene; never edit an existing canvas.
   Only explicit partial previews may create silent, non-relinkable cards. */
TsMosaic *ts_rpp_preview_scene(const TsRppPreview *p,int allow_partial,char *error,size_t size);
#endif
