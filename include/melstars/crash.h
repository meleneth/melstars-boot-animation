#ifndef MELSTARS_CRASH_H
#define MELSTARS_CRASH_H

#ifdef __cplusplus
extern "C" {
#endif

void melstars_crash_install (const char *component);
void melstars_crash_mark_shutdown (const char *component);
typedef enum
{
        MELSTARS_CRASH_CONTEXT_NONE,
        MELSTARS_CRASH_CONTEXT_VIEW_STEP,
        MELSTARS_CRASH_CONTEXT_VIEW_DRAW_BEGIN,
        MELSTARS_CRASH_CONTEXT_VIEW_DRAW_CLIPPED,
        MELSTARS_CRASH_CONTEXT_VIEW_DRAW_FILLED
} melstars_crash_context_phase_t;

void melstars_crash_record_render_context (melstars_crash_context_phase_t phase,
                                           unsigned long                  frame,
                                           unsigned long                  view_id,
                                           unsigned long                  draw_count,
                                           unsigned long                  display_width,
                                           unsigned long                  display_height,
                                           unsigned long                  buffer_width,
                                           unsigned long                  buffer_height,
                                           int                            area_x,
                                           int                            area_y,
                                           int                            area_width,
                                           int                            area_height,
                                           unsigned long                  clip_x,
                                           unsigned long                  clip_y,
                                           unsigned long                  clip_width,
                                           unsigned long                  clip_height);

#ifdef __cplusplus
}
#endif

#endif
