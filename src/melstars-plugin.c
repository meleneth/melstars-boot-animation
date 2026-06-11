#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "melstars/crash.h"
#include "melstars/effect.h"

#include "ply-boot-splash-plugin.h"
#include "ply-event-loop.h"
#include "ply-list.h"
#include "ply-pixel-buffer.h"
#include "ply-pixel-display.h"
#include "ply-trigger.h"

typedef enum
{
        MELSTARS_DISPLAY_NORMAL,
        MELSTARS_DISPLAY_PASSWORD
} melstars_display_state_t;

typedef struct
{
        ply_boot_splash_plugin_t *plugin;
        ply_pixel_display_t      *display;
        melstars_effect_t        *effect;
        unsigned long             id;
        unsigned long             draw_count;
} view_t;

struct _ply_boot_splash_plugin
{
        ply_event_loop_t        *loop;
        ply_list_t              *views;
        unsigned long            frame;
        bool                     is_visible;
        bool                     is_animating;
        bool                     is_destroying;
        melstars_display_state_t state;
        char                     prompt[160];
        int                      bullets;
        char                     message[160];
        unsigned long            next_view_id;
};

__attribute__((visibility("default")))
ply_boot_splash_plugin_interface_t *ply_boot_splash_plugin_get_interface (void);

static const char melstars_plugin_build_marker[] __attribute__((used)) =
        "melstars build: plymouth-plugin crash-context-v1";

static void on_timeout (void             *user_data,
                        ply_event_loop_t *loop);

static uint8_t
font_row (char c,
          int  row)
{
        static const uint8_t digits[10][7] = {
                { 0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e },
                { 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e },
                { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f },
                { 0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e },
                { 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 },
                { 0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x1e },
                { 0x0e, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x0e },
                { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
                { 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e },
                { 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x0e },
        };

        if (c >= '0' && c <= '9')
                return digits[c - '0'][row];

        switch (c) {
        case '*': return (uint8_t[]) { 0x00, 0x04, 0x15, 0x0e, 0x15, 0x04, 0x00 }[row];
        case ':': return (uint8_t[]) { 0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00 }[row];
        case '.': return (uint8_t[]) { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c }[row];
        case '-': return (uint8_t[]) { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 }[row];
        case '_': return (uint8_t[]) { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f }[row];
        case '/': return (uint8_t[]) { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 }[row];
        case ' ': return 0x00;
        default: break;
        }

        c = (char) (c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c);
        switch (c) {
        case 'A': return (uint8_t[]) { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }[row];
        case 'B': return (uint8_t[]) { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e }[row];
        case 'C': return (uint8_t[]) { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e }[row];
        case 'D': return (uint8_t[]) { 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e }[row];
        case 'E': return (uint8_t[]) { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f }[row];
        case 'F': return (uint8_t[]) { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 }[row];
        case 'G': return (uint8_t[]) { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f }[row];
        case 'H': return (uint8_t[]) { 0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }[row];
        case 'I': return (uint8_t[]) { 0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e }[row];
        case 'J': return (uint8_t[]) { 0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0e }[row];
        case 'K': return (uint8_t[]) { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 }[row];
        case 'L': return (uint8_t[]) { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f }[row];
        case 'M': return (uint8_t[]) { 0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11 }[row];
        case 'N': return (uint8_t[]) { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 }[row];
        case 'O': return (uint8_t[]) { 0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }[row];
        case 'P': return (uint8_t[]) { 0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10 }[row];
        case 'Q': return (uint8_t[]) { 0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d }[row];
        case 'R': return (uint8_t[]) { 0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11 }[row];
        case 'S': return (uint8_t[]) { 0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e }[row];
        case 'T': return (uint8_t[]) { 0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }[row];
        case 'U': return (uint8_t[]) { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }[row];
        case 'V': return (uint8_t[]) { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04 }[row];
        case 'W': return (uint8_t[]) { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a }[row];
        case 'X': return (uint8_t[]) { 0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11 }[row];
        case 'Y': return (uint8_t[]) { 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04 }[row];
        case 'Z': return (uint8_t[]) { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f }[row];
        default: return (uint8_t[]) { 0x1f, 0x11, 0x02, 0x04, 0x04, 0x00, 0x04 }[row];
        }
}

static int
text_width (const char *text,
            int         scale)
{
        return (int) strlen (text) * 6 * scale;
}

static void
draw_text (view_t      *view,
           int          x,
           int          y,
           const char  *text,
           int          scale,
           uint32_t     color)
{
        uint32_t *pixels = melstars_effect_pixels (view->effect);
        unsigned long width = melstars_effect_width (view->effect);
        unsigned long height = melstars_effect_height (view->effect);
        int i;

        if (pixels == NULL)
                return;

        for (i = 0; text[i] != '\0'; i++) {
                int row;
                for (row = 0; row < 7; row++) {
                        uint8_t bits = font_row (text[i], row);
                        int col;
                        for (col = 0; col < 5; col++) {
                                if (bits & (1 << (4 - col))) {
                                        int yy;
                                        for (yy = 0; yy < scale; yy++) {
                                                int xx;
                                                for (xx = 0; xx < scale; xx++) {
                                                        int px = x + i * 6 * scale + col * scale + xx;
                                                        int py = y + row * scale + yy;
                                                        if (px >= 0 && py >= 0 &&
                                                            (unsigned long) px < width &&
                                                            (unsigned long) py < height)
                                                                pixels[(size_t) py * width + (size_t) px] = color;
                                                }
                                        }
                                }
                        }
                }
        }
}

static void
draw_overlay (view_t *view)
{
        ply_boot_splash_plugin_t *plugin = view->plugin;
        unsigned long width = melstars_effect_width (view->effect);
        unsigned long height = melstars_effect_height (view->effect);
        int scale = height >= 900 ? 3 : 2;
        uint32_t color = 0xffbffff0;

        if (plugin->message[0] != '\0')
                draw_text (view, 24, (int) height - (10 * scale) - 24,
                           plugin->message, scale, color);

        if (plugin->state == MELSTARS_DISPLAY_PASSWORD) {
                char bullets[65];
                int count = plugin->bullets;
                int prompt_x;
                int prompt_y;
                int i;

                if (count > 64)
                        count = 64;

                for (i = 0; i < count; i++)
                        bullets[i] = '*';
                bullets[count] = '\0';

                prompt_x = ((int) width - text_width (plugin->prompt, scale)) / 2;
                prompt_y = (int) (height * 0.72);
                draw_text (view, prompt_x, prompt_y, plugin->prompt, scale, 0xffd8fff0);

                if (count > 0)
                        draw_text (view, ((int) width - text_width (bullets, scale)) / 2,
                                   prompt_y + 10 * scale, bullets, scale, 0xff58ff99);
        }
}

static void
view_step (view_t        *view,
           unsigned long  width,
           unsigned long  height)
{
        melstars_crash_record_render_context (MELSTARS_CRASH_CONTEXT_VIEW_STEP,
                                              view->plugin->frame,
                                              view->id,
                                              view->draw_count,
                                              width,
                                              height,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0);
        if (!melstars_effect_resize (view->effect, width, height))
                return;

        melstars_effect_render (view->effect, view->plugin->frame);
        draw_overlay (view);
}

static bool
clip_draw_area (unsigned long    display_width,
                unsigned long    display_height,
                int              x,
                int              y,
                int              width,
                int              height,
                ply_rectangle_t *area)
{
        long clipped_x = x;
        long clipped_y = y;
        long clipped_width = width;
        long clipped_height = height;
        unsigned long remaining_width;
        unsigned long remaining_height;

        if (area == NULL || width <= 0 || height <= 0 ||
            display_width == 0 || display_height == 0)
                return false;

        if (clipped_x < 0) {
                clipped_width += clipped_x;
                clipped_x = 0;
        }

        if (clipped_y < 0) {
                clipped_height += clipped_y;
                clipped_y = 0;
        }

        if (clipped_width <= 0 || clipped_height <= 0 ||
            (unsigned long) clipped_x >= display_width ||
            (unsigned long) clipped_y >= display_height)
                return false;

        remaining_width = display_width - (unsigned long) clipped_x;
        remaining_height = display_height - (unsigned long) clipped_y;

        if ((unsigned long) clipped_width > remaining_width)
                clipped_width = (long) remaining_width;

        if ((unsigned long) clipped_height > remaining_height)
                clipped_height = (long) remaining_height;

        if (clipped_width <= 0 || clipped_height <= 0)
                return false;

        area->x = clipped_x;
        area->y = clipped_y;
        area->width = (unsigned long) clipped_width;
        area->height = (unsigned long) clipped_height;

        return true;
}

static void
view_draw (view_t             *view,
           ply_pixel_buffer_t *pixel_buffer,
           int                 x,
           int                 y,
           int                 width,
           int                 height)
{
        unsigned long display_width = ply_pixel_display_get_width (view->display);
        unsigned long display_height = ply_pixel_display_get_height (view->display);
        unsigned long buffer_width = ply_pixel_buffer_get_width (pixel_buffer);
        unsigned long buffer_height = ply_pixel_buffer_get_height (pixel_buffer);
        unsigned long drawable_width = display_width < buffer_width ? display_width : buffer_width;
        unsigned long drawable_height = display_height < buffer_height ? display_height : buffer_height;
        uint32_t *pixels;
        ply_rectangle_t area;
        ply_rectangle_t image_area;

        view->draw_count++;
        melstars_crash_record_render_context (MELSTARS_CRASH_CONTEXT_VIEW_DRAW_BEGIN,
                                              view->plugin->frame,
                                              view->id,
                                              view->draw_count,
                                              display_width,
                                              display_height,
                                              buffer_width,
                                              buffer_height,
                                              x,
                                              y,
                                              width,
                                              height,
                                              0,
                                              0,
                                              0,
                                              0);
        if (!clip_draw_area (drawable_width, drawable_height, x, y, width, height, &area))
                return;

        melstars_crash_record_render_context (MELSTARS_CRASH_CONTEXT_VIEW_DRAW_CLIPPED,
                                              view->plugin->frame,
                                              view->id,
                                              view->draw_count,
                                              display_width,
                                              display_height,
                                              buffer_width,
                                              buffer_height,
                                              x,
                                              y,
                                              width,
                                              height,
                                              area.x,
                                              area.y,
                                              area.width,
                                              area.height);

        if (melstars_effect_pixels (view->effect) == NULL ||
            melstars_effect_width (view->effect) != display_width ||
            melstars_effect_height (view->effect) != display_height)
                view_step (view, display_width, display_height);

        pixels = melstars_effect_pixels (view->effect);
        if (pixels == NULL)
                return;

        image_area.x = 0;
        image_area.y = 0;
        image_area.width = melstars_effect_width (view->effect);
        image_area.height = melstars_effect_height (view->effect);

        ply_pixel_buffer_fill_with_argb32_data_with_clip (pixel_buffer,
                                                          &image_area,
                                                          &area,
                                                          pixels);
        melstars_crash_record_render_context (MELSTARS_CRASH_CONTEXT_VIEW_DRAW_FILLED,
                                              view->plugin->frame,
                                              view->id,
                                              view->draw_count,
                                              display_width,
                                              display_height,
                                              buffer_width,
                                              buffer_height,
                                              x,
                                              y,
                                              width,
                                              height,
                                              area.x,
                                              area.y,
                                              area.width,
                                              area.height);
}

static void
on_draw (void                *user_data,
         ply_pixel_buffer_t  *pixel_buffer,
         int                  x,
         int                  y,
         int                  width,
         int                  height,
         ply_pixel_display_t *display)
{
        view_t *view = user_data;

        (void) display;

        view_draw (view, pixel_buffer, x, y, width, height);
}

static view_t *
view_new (ply_boot_splash_plugin_t *plugin,
          ply_pixel_display_t      *display)
{
        view_t *view = calloc (1, sizeof(view_t));

        if (view == NULL)
                return NULL;

        view->plugin = plugin;
        view->display = display;
        view->id = ++plugin->next_view_id;
        view->effect = melstars_effect_new ();
        if (view->effect == NULL) {
                free (view);
                return NULL;
        }

        return view;
}

static void
view_free (view_t *view)
{
        if (view == NULL)
                return;

        melstars_effect_free (view->effect);
        free (view);
}

static void
redraw_views (ply_boot_splash_plugin_t *plugin)
{
        ply_list_node_t *node;

        for (node = ply_list_get_first_node (plugin->views);
             node != NULL;
             ) {
                ply_list_node_t *next_node = ply_list_get_next_node (plugin->views, node);
                view_t *view = ply_list_node_get_data (node);
                unsigned long width = ply_pixel_display_get_width (view->display);
                unsigned long height = ply_pixel_display_get_height (view->display);
                ply_pixel_display_draw_area (view->display, 0, 0, width, height);

                node = next_node;
        }
}

static void
schedule_next_frame (ply_boot_splash_plugin_t *plugin)
{
        if (plugin->is_destroying ||
            !plugin->is_visible ||
            !plugin->is_animating ||
            plugin->loop == NULL)
                return;

        if (ply_list_get_first_node (plugin->views) == NULL)
                return;
        ply_event_loop_watch_for_timeout (plugin->loop,
                                          1.0 / MELSTARS_FRAMES_PER_SECOND,
                                          on_timeout,
                                          plugin);
}

static void
on_timeout (void             *user_data,
            ply_event_loop_t *loop)
{
        ply_boot_splash_plugin_t *plugin = user_data;
        ply_list_node_t *node;

        (void) loop;
        if (plugin == NULL || plugin->is_destroying)
                return;

        if (!plugin->is_visible || !plugin->is_animating) {
                return;
        }

        plugin->frame++;
        for (node = ply_list_get_first_node (plugin->views);
             node != NULL;
             ) {
                ply_list_node_t *next_node = ply_list_get_next_node (plugin->views, node);
                view_t *view = ply_list_node_get_data (node);
                view_step (view,
                           ply_pixel_display_get_width (view->display),
                           ply_pixel_display_get_height (view->display));
                node = next_node;
        }

        redraw_views (plugin);
        schedule_next_frame (plugin);
}

static void
start_animation (ply_boot_splash_plugin_t *plugin)
{
        if (plugin->is_animating)
                return;

        plugin->is_animating = true;
        on_timeout (plugin, plugin->loop);
}

static void
stop_animation (ply_boot_splash_plugin_t *plugin)
{
        if (!plugin->is_animating)
                return;

        plugin->is_animating = false;
        if (plugin->loop != NULL) {
                ply_event_loop_stop_watching_for_timeout (plugin->loop,
                                                          on_timeout,
                                                          plugin);
        }
}

static void
detach_from_event_loop (ply_boot_splash_plugin_t *plugin)
{
        stop_animation (plugin);
        plugin->loop = NULL;
}

static ply_boot_splash_plugin_t *
create_plugin (ply_key_file_t *key_file)
{
        ply_boot_splash_plugin_t *plugin;

        (void) key_file;

        melstars_crash_install ("plymouth-plugin");
        plugin = calloc (1, sizeof(ply_boot_splash_plugin_t));
        if (plugin == NULL)
                return NULL;

        plugin->views = ply_list_new ();
        plugin->state = MELSTARS_DISPLAY_NORMAL;
        strcpy (plugin->prompt, "Password:");

        return plugin;
}

static void
destroy_plugin (ply_boot_splash_plugin_t *plugin)
{
        ply_list_node_t *node;

        if (plugin == NULL)
                return;

        plugin->is_destroying = true;
        melstars_crash_mark_shutdown ("plymouth-plugin");

        if (plugin->loop != NULL)
                detach_from_event_loop (plugin);

        node = ply_list_get_first_node (plugin->views);
        while (node != NULL) {
                ply_list_node_t *next_node = ply_list_get_next_node (plugin->views, node);
                view_free (ply_list_node_get_data (node));
                ply_list_remove_node (plugin->views, node);
                node = next_node;
        }

        ply_list_free (plugin->views);
        free (plugin);
}

static void
add_pixel_display (ply_boot_splash_plugin_t *plugin,
                   ply_pixel_display_t      *display)
{
        view_t *view = view_new (plugin, display);

        if (view == NULL)
                return;

        ply_pixel_display_set_draw_handler (display, on_draw, view);
        ply_list_append_data (plugin->views, view);
        if (plugin->is_visible)
                redraw_views (plugin);
}

static void
remove_pixel_display (ply_boot_splash_plugin_t *plugin,
                      ply_pixel_display_t      *display)
{
        ply_list_node_t *node;

        node = ply_list_get_first_node (plugin->views);
        while (node != NULL) {
                ply_list_node_t *next_node = ply_list_get_next_node (plugin->views, node);
                view_t *view = ply_list_node_get_data (node);

                if (view->display == display) {
                        ply_pixel_display_set_draw_handler (display, NULL, NULL);
                        view_free (view);
                        ply_list_remove_node (plugin->views, node);
                        return;
                }

                node = next_node;
        }
}

static bool
show_splash_screen (ply_boot_splash_plugin_t *plugin,
                    ply_event_loop_t         *loop,
                    ply_buffer_t             *boot_buffer,
                    ply_boot_splash_mode_t    mode)
{
        (void) boot_buffer;
        (void) mode;

        plugin->loop = loop;
        plugin->is_visible = true;
        start_animation (plugin);

        return true;
}

static void
hide_splash_screen (ply_boot_splash_plugin_t *plugin,
                    ply_event_loop_t         *loop)
{
        (void) loop;

        plugin->is_visible = false;
        detach_from_event_loop (plugin);
}

static void
display_normal (ply_boot_splash_plugin_t *plugin)
{
        plugin->state = MELSTARS_DISPLAY_NORMAL;
        plugin->bullets = 0;
        redraw_views (plugin);
}

static void
display_password (ply_boot_splash_plugin_t *plugin,
                  const char               *prompt,
                  int                       bullets)
{
        plugin->state = MELSTARS_DISPLAY_PASSWORD;
        plugin->bullets = bullets;

        if (prompt != NULL && prompt[0] != '\0') {
                strncpy (plugin->prompt, prompt, sizeof(plugin->prompt) - 1);
                plugin->prompt[sizeof(plugin->prompt) - 1] = '\0';
        } else {
                strcpy (plugin->prompt, "Password:");
        }
        redraw_views (plugin);
}

static void
display_message (ply_boot_splash_plugin_t *plugin,
                 const char               *message)
{
        if (message == NULL)
                plugin->message[0] = '\0';
        else {
                strncpy (plugin->message, message, sizeof(plugin->message) - 1);
                plugin->message[sizeof(plugin->message) - 1] = '\0';
        }
        redraw_views (plugin);
}

static void
update_status (ply_boot_splash_plugin_t *plugin,
               const char               *status)
{
        display_message (plugin, status);
}

static void
hide_message (ply_boot_splash_plugin_t *plugin,
              const char               *message)
{
        (void) message;

        plugin->message[0] = '\0';
        redraw_views (plugin);
}

static void
become_idle (ply_boot_splash_plugin_t *plugin,
             ply_trigger_t            *idle_trigger)
{
        stop_animation (plugin);
        ply_trigger_pull (idle_trigger, NULL);
}

__attribute__((visibility("default")))
ply_boot_splash_plugin_interface_t *
ply_boot_splash_plugin_get_interface (void)
{
        static ply_boot_splash_plugin_interface_t plugin_interface =
        {
                .create_plugin = create_plugin,
                .destroy_plugin = destroy_plugin,
                .add_pixel_display = add_pixel_display,
                .remove_pixel_display = remove_pixel_display,
                .show_splash_screen = show_splash_screen,
                .hide_splash_screen = hide_splash_screen,
                .update_status = update_status,
                .display_normal = display_normal,
                .display_password = display_password,
                .display_prompt = NULL,
                .display_message = display_message,
                .hide_message = hide_message,
                .become_idle = become_idle,
        };

        return &plugin_interface;
}
