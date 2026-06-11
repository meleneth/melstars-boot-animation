#define ply_event_loop_stop_watching_for_timeout melstars_test_stop_watching_for_timeout
#define ply_event_loop_watch_for_timeout melstars_test_watch_for_timeout
#define ply_pixel_display_draw_area melstars_test_display_draw_area
#define ply_pixel_display_get_height melstars_test_display_get_height
#define ply_pixel_display_get_width melstars_test_display_get_width
#define ply_pixel_display_set_draw_handler melstars_test_display_set_draw_handler

#include "../src/melstars-plugin.c"

#undef ply_event_loop_stop_watching_for_timeout
#undef ply_event_loop_watch_for_timeout
#undef ply_pixel_display_draw_area
#undef ply_pixel_display_get_height
#undef ply_pixel_display_get_width
#undef ply_pixel_display_set_draw_handler

#include <stdint.h>

struct _ply_pixel_display
{
        unsigned long width;
        unsigned long height;
        unsigned long buffer_width;
        unsigned long buffer_height;
        ply_pixel_display_draw_handler_t draw_handler;
        void *draw_handler_data;
        unsigned long draw_count;
        unsigned long lit_pixel_count;
        unsigned long updated_region_count;
        unsigned long bad_updated_region_count;
};

static ply_event_loop_timeout_handler_t pending_timeout_handler;
static void *pending_timeout_data;
static unsigned long pending_timeout_count;

static void run_pending_timeout (void);

static void
check_updated_regions (ply_pixel_display_t *display,
                       ply_pixel_buffer_t  *pixel_buffer)
{
        ply_region_t *updated_region = ply_pixel_buffer_get_updated_areas (pixel_buffer);
        ply_list_t *updated_areas = ply_region_get_sorted_rectangle_list (updated_region);
        ply_list_node_t *node;
        unsigned long max_width = display->buffer_width != 0 ? display->buffer_width : display->width;
        unsigned long max_height = display->buffer_height != 0 ? display->buffer_height : display->height;

        for (node = ply_list_get_first_node (updated_areas);
             node != NULL;
             node = ply_list_get_next_node (updated_areas, node)) {
                ply_rectangle_t *area = ply_list_node_get_data (node);

                display->updated_region_count++;
                if (area->x < 0 || area->y < 0 ||
                    area->width == 0 || area->height == 0 ||
                    (unsigned long) area->x > max_width ||
                    (unsigned long) area->y > max_height ||
                    area->width > max_width - (unsigned long) area->x ||
                    area->height > max_height - (unsigned long) area->y)
                        display->bad_updated_region_count++;
        }
}

static view_t *
first_view (ply_boot_splash_plugin_t *plugin)
{
        ply_list_node_t *node = ply_list_get_first_node (plugin->views);

        return node == NULL ? NULL : ply_list_node_get_data (node);
}

static bool
first_view_effect_size_is (ply_boot_splash_plugin_t *plugin,
                           unsigned long             width,
                           unsigned long             height)
{
        view_t *view = first_view (plugin);

        return view != NULL &&
               melstars_effect_width (view->effect) == width &&
               melstars_effect_height (view->effect) == height;
}

unsigned long
melstars_test_display_get_width (ply_pixel_display_t *display)
{
        return display->width;
}

unsigned long
melstars_test_display_get_height (ply_pixel_display_t *display)
{
        return display->height;
}

void
melstars_test_display_set_draw_handler (ply_pixel_display_t             *display,
                                        ply_pixel_display_draw_handler_t draw_handler,
                                        void                            *user_data)
{
        display->draw_handler = draw_handler;
        display->draw_handler_data = user_data;
}

void
melstars_test_display_draw_area (ply_pixel_display_t *display,
                                 int                  x,
                                 int                  y,
                                 int                  width,
                                 int                  height)
{
        ply_pixel_buffer_t *pixel_buffer;
        ply_rectangle_t clip_area;
        uint32_t *pixels;
        unsigned long buffer_width = display->buffer_width != 0 ? display->buffer_width : display->width;
        unsigned long buffer_height = display->buffer_height != 0 ? display->buffer_height : display->height;
        unsigned long i;
        unsigned long pixel_count;

        if (display->draw_handler == NULL)
                return;

        if (width <= 0 || height <= 0)
                return;

        pixel_buffer = ply_pixel_buffer_new (buffer_width, buffer_height);
        if (pixel_buffer == NULL)
                return;

        clip_area.x = x;
        clip_area.y = y;
        clip_area.width = (unsigned long) width;
        clip_area.height = (unsigned long) height;
        ply_pixel_buffer_push_clip_area (pixel_buffer, &clip_area);
        display->draw_handler (display->draw_handler_data,
                               pixel_buffer,
                               x,
                               y,
                               width,
                               height,
                               display);
        check_updated_regions (display, pixel_buffer);
        ply_pixel_buffer_pop_clip_area (pixel_buffer);

        pixels = ply_pixel_buffer_get_argb32_data (pixel_buffer);
        pixel_count = buffer_width * buffer_height;
        for (i = 0; i < pixel_count; i++) {
                if (pixels[i] != 0 && pixels[i] != 0xff000000)
                        display->lit_pixel_count++;
        }

        display->draw_count++;
        ply_pixel_buffer_free (pixel_buffer);
}

static void
run_frame (ply_boot_splash_plugin_t *plugin)
{
        if (pending_timeout_count > 0)
                run_pending_timeout ();
        else
                on_timeout (plugin, NULL);
}

static void
run_pending_timeout (void)
{
        ply_event_loop_timeout_handler_t handler = pending_timeout_handler;
        void *user_data = pending_timeout_data;

        pending_timeout_handler = NULL;
        pending_timeout_data = NULL;
        if (pending_timeout_count > 0)
                pending_timeout_count--;

        if (handler != NULL)
                handler (user_data, NULL);
}

static void
set_mode (ply_pixel_display_t *display,
          unsigned long        display_width,
          unsigned long        display_height,
          unsigned long        buffer_width,
          unsigned long        buffer_height)
{
        display->width = display_width;
        display->height = display_height;
        display->buffer_width = buffer_width;
        display->buffer_height = buffer_height;
}

void
melstars_test_watch_for_timeout (ply_event_loop_t                *loop,
                                 double                           seconds,
                                 ply_event_loop_timeout_handler_t timeout_handler,
                                 void                            *user_data)
{
        (void) loop;
        (void) seconds;

        pending_timeout_handler = timeout_handler;
        pending_timeout_data = user_data;
        pending_timeout_count++;
}

void
melstars_test_stop_watching_for_timeout (ply_event_loop_t                *loop,
                                         ply_event_loop_timeout_handler_t timeout_handler,
                                         void                            *user_data)
{
        (void) loop;

        if (pending_timeout_handler == timeout_handler &&
            pending_timeout_data == user_data) {
                pending_timeout_handler = NULL;
                pending_timeout_data = NULL;
                if (pending_timeout_count > 0)
                        pending_timeout_count--;
        }
}

int
main (void)
{
        ply_boot_splash_plugin_interface_t *interface;
        ply_boot_splash_plugin_t *plugin;
        ply_pixel_display_t display = {
                .width = 640,
                .height = 360,
        };
        int i;

        interface = ply_boot_splash_plugin_get_interface ();
        if (interface == NULL || interface->create_plugin == NULL)
                return 2;

        plugin = interface->create_plugin (NULL);
        if (plugin == NULL)
                return 3;

        interface->add_pixel_display (plugin, &display);
        if (display.draw_handler == NULL)
                return 4;

        if (!interface->show_splash_screen (plugin, NULL, NULL, PLY_BOOT_SPLASH_MODE_BOOT_UP))
                return 5;

        for (i = 0; i < 10; i++) {
                interface->display_message (plugin, "melstars plugin harness");
                run_frame (plugin);
                melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);
        }

        set_mode (&display, 1024, 768, 640, 360);
        run_frame (plugin);
        melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);
        if (!first_view_effect_size_is (plugin, 1024, 768))
                return 8;
        melstars_test_display_draw_area (&display, 512, 300, 700, 600);

        set_mode (&display, 320, 200, 1024, 768);
        run_frame (plugin);
        melstars_test_display_draw_area (&display, 0, 0, 1024, 768);
        if (!first_view_effect_size_is (plugin, 320, 200))
                return 9;
        melstars_test_display_draw_area (&display, -64, -48, 180, 120);

        set_mode (&display, 2560, 1600, 1920, 1080);
        run_frame (plugin);
        melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);
        if (!first_view_effect_size_is (plugin, 2560, 1600))
                return 10;

        set_mode (&display, 2560, 1600, 0, 0);
        run_frame (plugin);
        melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);
        if (!first_view_effect_size_is (plugin, 2560, 1600))
                return 11;

        set_mode (&display, 0, 0, 1920, 1080);
        melstars_test_display_draw_area (&display, 0, 0, 1920, 1080);

        set_mode (&display, 640, 360, 0, 0);
        run_frame (plugin);

        interface->display_password (plugin, "Disk password:", 72);
        melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);

        interface->display_normal (plugin);
        melstars_test_display_draw_area (&display, 17, 23, 91, 47);
        interface->update_status (plugin, "updating boot status");
        melstars_test_display_draw_area (&display, 19, 29, 73, 41);
        melstars_test_display_draw_area (&display, -100, -50, 220, 140);
        melstars_test_display_draw_area (&display, 600, 320, 200, 100);
        melstars_test_display_draw_area (&display, 700, 400, 20, 20);
        melstars_test_display_draw_area (&display, 0, 0, -1, 100);

        interface->hide_splash_screen (plugin, NULL);
        if (pending_timeout_count != 0)
                return 7;

        run_pending_timeout ();

        interface->remove_pixel_display (plugin, &display);
        interface->destroy_plugin (plugin);

        run_pending_timeout ();

        if (display.bad_updated_region_count != 0)
                return 12;

        if (display.updated_region_count == 0)
                return 13;

        return display.draw_count > 0 && display.lit_pixel_count > 0 ? 0 : 6;
}
