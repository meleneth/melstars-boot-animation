#define _GNU_SOURCE

#include <fenv.h>
#include <stdint.h>
#include <stdlib.h>

#include "melstars/effect.h"

static int
has_lit_pixels (uint32_t *pixels,
                unsigned long width,
                unsigned long height)
{
        unsigned long i;
        unsigned long pixels_count = width * height;

        for (i = 0; i < pixels_count; i++) {
                if (pixels[i] != 0xff000000)
                        return 1;
        }

        return 0;
}

int
main (int    argc,
      char **argv)
{
        melstars_effect_t *effect;
        static const unsigned long weird_frames[] = {
                1000UL,
                1000000UL,
                1000000000UL,
                4294967295UL,
                (unsigned long) -1,
        };
        unsigned long width;
        unsigned long height;
        unsigned long frame;
        size_t i;
        int saw_lit_pixels = 0;

        if (argc != 3)
                return 2;

        feenableexcept (FE_DIVBYZERO | FE_INVALID | FE_OVERFLOW);

        width = strtoul (argv[1], NULL, 10);
        height = strtoul (argv[2], NULL, 10);

        effect = melstars_effect_new ();
        if (effect == NULL)
                return 3;

        if (!melstars_effect_resize (effect, width, height)) {
                melstars_effect_free (effect);
                return 4;
        }

        for (frame = 0; frame < 240; frame++) {
                melstars_effect_render (effect, frame);
                saw_lit_pixels |= has_lit_pixels (melstars_effect_pixels (effect), width, height);
        }

        for (i = 0; i < sizeof(weird_frames) / sizeof(weird_frames[0]); i++) {
                melstars_effect_render (effect, weird_frames[i]);
                saw_lit_pixels |= has_lit_pixels (melstars_effect_pixels (effect), width, height);
        }

        melstars_effect_free (effect);

        return saw_lit_pixels ? 0 : 5;
}
