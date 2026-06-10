#ifndef MELSTARS_EFFECT_H
#define MELSTARS_EFFECT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MELSTARS_FRAMES_PER_SECOND 30.0

typedef struct melstars_effect melstars_effect_t;

melstars_effect_t *melstars_effect_new (void);
void melstars_effect_free (melstars_effect_t *effect);

bool melstars_effect_resize (melstars_effect_t *effect,
                             unsigned long      width,
                             unsigned long      height);
void melstars_effect_render (melstars_effect_t *effect,
                             unsigned long      frame);

uint32_t *melstars_effect_pixels (melstars_effect_t *effect);
unsigned long melstars_effect_width (const melstars_effect_t *effect);
unsigned long melstars_effect_height (const melstars_effect_t *effect);

#ifdef __cplusplus
}
#endif

#endif
