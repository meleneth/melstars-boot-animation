#include "melstars/effect.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define FLAMEPIX 254
#define NUM_STARS 1200
#define PROJECTION 256.0
#define CAMERA_Z 1024.0

typedef struct
{
        double x;
        double y;
        double z;
} star_t;

struct melstars_effect
{
        unsigned long width;
        unsigned long height;
        uint8_t      *flame;
        uint8_t      *scratch;
        uint32_t     *argb;
        uint32_t      palette[FLAMEPIX + 1];
        star_t        stars[NUM_STARS];
        uint32_t      random_state;
};

static double
random_unit (melstars_effect_t *effect)
{
        effect->random_state = effect->random_state * 1103515245u + 12345u;
        return (double) ((effect->random_state / 65536u) % 32768u) / 32767.0;
}

static void
init_palette (melstars_effect_t *effect)
{
        int i;

        effect->palette[0] = 0xff000000;

        for (i = 1; i <= FLAMEPIX; i++) {
                uint8_t r = (uint8_t) i;
                uint8_t g = (uint8_t) (255 - i);
                uint8_t b = (uint8_t) ((i + ((i * 37) % 80)) % 255);

                effect->palette[i] = 0xff000000 | ((uint32_t) r << 16) | ((uint32_t) g << 8) | b;
        }
}

static void
seed_stars (melstars_effect_t *effect)
{
        int i;

        effect->random_state = 1;

        for (i = 0; i < NUM_STARS; i++) {
                effect->stars[i].x = ((random_unit (effect) * 320.0) - 160.0) * 3.0;
                effect->stars[i].y = ((random_unit (effect) * 320.0) - 160.0) * 3.0;
                effect->stars[i].z = ((random_unit (effect) * 128.0) - 64.0) * 5.0;
        }
}

static void
release_buffers (melstars_effect_t *effect)
{
        free (effect->flame);
        free (effect->scratch);
        free (effect->argb);
        effect->flame = NULL;
        effect->scratch = NULL;
        effect->argb = NULL;
        effect->width = 0;
        effect->height = 0;
}

static void
rotate_pair (double  a,
             double  b,
             double  angle,
             double *out_a,
             double *out_b)
{
        double c = cos (angle);
        double s = sin (angle);

        *out_a = c * a - s * b;
        *out_b = s * a + c * b;
}

static void
put_pixel (melstars_effect_t *effect,
           int                x,
           int                y,
           uint8_t            value)
{
        if (x < 0 || y < 0 || (unsigned long) x >= effect->width || (unsigned long) y >= effect->height)
                return;

        effect->flame[(size_t) y * effect->width + (size_t) x] = value;
}

static void
draw_stars (melstars_effect_t *effect,
            double             angle)
{
        double cx = effect->width / 2.0;
        double cy = effect->height / 2.0;
        double projection_scale = fmin (effect->width, effect->height) / 960.0;
        int i;

        if (projection_scale < 0.45)
                projection_scale = 0.45;

        if (!isfinite (projection_scale))
                return;

        for (i = 0; i < NUM_STARS; i++) {
                double rx = effect->stars[i].x;
                double ry = effect->stars[i].y;
                double rz = effect->stars[i].z;
                double a;
                double b;
                double denom;
                double projected_x;
                double projected_y;
                int px;
                int py;

                rotate_pair (ry, rz, angle, &a, &b);
                ry = a;
                rz = b;

                rotate_pair (rx, rz, angle, &a, &b);
                rx = a;
                rz = b;

                rotate_pair (rx, ry, angle, &a, &b);
                rx = a;
                ry = b;

                denom = rz - CAMERA_Z;
                if (!isfinite (denom) || denom > -1.0)
                        continue;

                projected_x = floor ((PROJECTION * projection_scale * rx) / denom + cx);
                projected_y = floor ((PROJECTION * projection_scale * ry) / denom + cy);

                if (!isfinite (projected_x) || !isfinite (projected_y) ||
                    projected_x < INT_MIN || projected_x > INT_MAX ||
                    projected_y < INT_MIN || projected_y > INT_MAX)
                        continue;

                px = (int) projected_x;
                py = (int) projected_y;

                put_pixel (effect, px, py, FLAMEPIX);
                put_pixel (effect, px + 1, py, 220);
                put_pixel (effect, px, py + 1, 190);
        }
}

static void
diffuse_flame (melstars_effect_t *effect)
{
        unsigned long x;
        unsigned long y;

        memset (effect->scratch, 0, effect->width * effect->height * sizeof(uint8_t));

        for (y = 1; y + 1 < effect->height; y++) {
                for (x = 1; x + 1 < effect->width; x++) {
                        size_t index = (size_t) y * effect->width + x;
                        unsigned int value;

                        value = (effect->flame[index - 1] +
                                 effect->flame[index + 1] +
                                 effect->flame[index - effect->width] +
                                 effect->flame[index + effect->width]) >> 2;

                        effect->scratch[index] = value > 0 ? (uint8_t) (value - 1) : 0;
                }
        }

        memcpy (effect->flame, effect->scratch, effect->width * effect->height * sizeof(uint8_t));
}

static void
render_flame (melstars_effect_t *effect)
{
        size_t pixels = effect->width * effect->height;
        size_t i;

        for (i = 0; i < pixels; i++)
                effect->argb[i] = effect->palette[effect->flame[i]];
}

melstars_effect_t *
melstars_effect_new (void)
{
        melstars_effect_t *effect = calloc (1, sizeof(melstars_effect_t));

        if (effect == NULL)
                return NULL;

        init_palette (effect);
        seed_stars (effect);

        return effect;
}

void
melstars_effect_free (melstars_effect_t *effect)
{
        if (effect == NULL)
                return;

        release_buffers (effect);
        free (effect);
}

bool
melstars_effect_resize (melstars_effect_t *effect,
                        unsigned long      width,
                        unsigned long      height)
{
        size_t pixels;

        if (effect == NULL)
                return false;

        if (effect->flame != NULL && effect->width == width && effect->height == height)
                return true;

        release_buffers (effect);

        if (width == 0 || height == 0)
                return false;

        if (height > SIZE_MAX / width)
                return false;

        pixels = width * height;

        if (pixels > SIZE_MAX / sizeof(uint32_t))
                return false;

        effect->flame = calloc (pixels, sizeof(uint8_t));
        effect->scratch = calloc (pixels, sizeof(uint8_t));
        effect->argb = calloc (pixels, sizeof(uint32_t));

        if (effect->flame == NULL || effect->scratch == NULL || effect->argb == NULL) {
                release_buffers (effect);
                return false;
        }

        effect->width = width;
        effect->height = height;
        seed_stars (effect);

        return true;
}

void
melstars_effect_render (melstars_effect_t *effect,
                        unsigned long      frame)
{
        double angle;

        if (effect == NULL || effect->argb == NULL)
                return;

        angle = (double) frame * 0.075;

        draw_stars (effect, angle);
        diffuse_flame (effect);
        render_flame (effect);
}

uint32_t *
melstars_effect_pixels (melstars_effect_t *effect)
{
        if (effect == NULL)
                return NULL;

        return effect->argb;
}

unsigned long
melstars_effect_width (const melstars_effect_t *effect)
{
        return effect == NULL ? 0 : effect->width;
}

unsigned long
melstars_effect_height (const melstars_effect_t *effect)
{
        return effect == NULL ? 0 : effect->height;
}
