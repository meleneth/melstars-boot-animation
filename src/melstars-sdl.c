#include "melstars/effect.h"
#include "melstars/crash.h"

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool
parse_ulong (const char    *value,
             unsigned long *out)
{
        char *end = NULL;
        unsigned long parsed;

        if (value == NULL || value[0] == '\0')
                return false;

        parsed = strtoul (value, &end, 10);
        if (end == NULL || *end != '\0' || parsed == 0)
                return false;

        *out = parsed;
        return true;
}

static void
usage (const char *argv0)
{
        fprintf (stderr,
                 "Usage: %s [--width WIDTH] [--height HEIGHT] [--fps FPS] [--duration SECONDS]\n",
                 argv0);
}

int
main (int    argc,
      char **argv)
{
        unsigned long requested_width = 960;
        unsigned long requested_height = 540;
        unsigned long fps = (unsigned long) MELSTARS_FRAMES_PER_SECOND;
        unsigned long duration_seconds = 0;
        melstars_effect_t *effect = NULL;
        SDL_Window *window = NULL;
        SDL_Renderer *renderer = NULL;
        SDL_Texture *texture = NULL;
        unsigned long texture_width = 0;
        unsigned long texture_height = 0;
        Uint64 start_ticks;
        unsigned long frame = 0;
        bool running = true;
        int i;
        int exit_status = 1;

        melstars_crash_install ("sdl-viewer");

        for (i = 1; i < argc; i++) {
                unsigned long parsed;

                if (strcmp (argv[i], "--width") == 0 && i + 1 < argc) {
                        if (!parse_ulong (argv[++i], &requested_width)) {
                                usage (argv[0]);
                                return 2;
                        }
                } else if (strcmp (argv[i], "--height") == 0 && i + 1 < argc) {
                        if (!parse_ulong (argv[++i], &requested_height)) {
                                usage (argv[0]);
                                return 2;
                        }
                } else if (strcmp (argv[i], "--fps") == 0 && i + 1 < argc) {
                        if (!parse_ulong (argv[++i], &fps)) {
                                usage (argv[0]);
                                return 2;
                        }
                } else if (strcmp (argv[i], "--duration") == 0 && i + 1 < argc) {
                        if (!parse_ulong (argv[++i], &duration_seconds)) {
                                usage (argv[0]);
                                return 2;
                        }
                } else if (strcmp (argv[i], "--help") == 0) {
                        usage (argv[0]);
                        return 0;
                } else {
                        usage (argv[0]);
                        return 2;
                }
        }

        if (!SDL_Init (SDL_INIT_VIDEO)) {
                fprintf (stderr, "SDL_Init failed: %s\n", SDL_GetError ());
                return 1;
        }

        window = SDL_CreateWindow ("Melstars SDL3 Viewer",
                                   (int) requested_width,
                                   (int) requested_height,
                                   SDL_WINDOW_RESIZABLE);
        if (window == NULL) {
                fprintf (stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError ());
                goto out;
        }

        renderer = SDL_CreateRenderer (window, NULL);
        if (renderer == NULL) {
                fprintf (stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError ());
                goto out;
        }

        effect = melstars_effect_new ();
        if (effect == NULL) {
                fprintf (stderr, "Could not allocate Melstars effect\n");
                goto out;
        }

        start_ticks = SDL_GetTicks ();

        while (running) {
                SDL_Event event;
                int window_width;
                int window_height;
                Uint64 frame_start = SDL_GetTicks ();

                while (SDL_PollEvent (&event)) {
                        if (event.type == SDL_EVENT_QUIT)
                                running = false;
                }

                SDL_GetWindowSize (window, &window_width, &window_height);
                if (window_width <= 0 || window_height <= 0) {
                        SDL_Delay (16);
                        continue;
                }

                if ((unsigned long) window_width != texture_width ||
                    (unsigned long) window_height != texture_height) {
                        if (texture != NULL)
                                SDL_DestroyTexture (texture);

                        texture = SDL_CreateTexture (renderer,
                                                     SDL_PIXELFORMAT_ARGB8888,
                                                     SDL_TEXTUREACCESS_STREAMING,
                                                     window_width,
                                                     window_height);
                        if (texture == NULL) {
                                fprintf (stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError ());
                                goto out;
                        }

                        texture_width = (unsigned long) window_width;
                        texture_height = (unsigned long) window_height;

                        if (!melstars_effect_resize (effect, texture_width, texture_height)) {
                                fprintf (stderr, "Could not resize Melstars effect\n");
                                goto out;
                        }
                }

                melstars_effect_render (effect, frame++);

                if (!SDL_UpdateTexture (texture,
                                        NULL,
                                        melstars_effect_pixels (effect),
                                        (int) (texture_width * sizeof(uint32_t)))) {
                        fprintf (stderr, "SDL_UpdateTexture failed: %s\n", SDL_GetError ());
                        goto out;
                }

                if (!SDL_RenderClear (renderer)) {
                        fprintf (stderr, "SDL_RenderClear failed: %s\n", SDL_GetError ());
                        goto out;
                }

                if (!SDL_RenderTexture (renderer, texture, NULL, NULL)) {
                        fprintf (stderr, "SDL_RenderTexture failed: %s\n", SDL_GetError ());
                        goto out;
                }

                if (!SDL_RenderPresent (renderer)) {
                        fprintf (stderr, "SDL_RenderPresent failed: %s\n", SDL_GetError ());
                        goto out;
                }

                if (duration_seconds > 0 &&
                    SDL_GetTicks () - start_ticks >= duration_seconds * 1000)
                        running = false;

                if (fps > 0) {
                        Uint64 elapsed = SDL_GetTicks () - frame_start;
                        Uint64 target = 1000 / fps;

                        if (elapsed < target)
                                SDL_Delay ((Uint32) (target - elapsed));
                }
        }

        exit_status = 0;

out:
        if (texture != NULL)
                SDL_DestroyTexture (texture);
        if (effect != NULL)
                melstars_effect_free (effect);
        if (renderer != NULL)
                SDL_DestroyRenderer (renderer);
        if (window != NULL)
                SDL_DestroyWindow (window);
        SDL_Quit ();

        return exit_status;
}
