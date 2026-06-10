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
        ply_pixel_display_draw_handler_t draw_handler;
        void *draw_handler_data;
        unsigned long draw_count;
        unsigned long lit_pixel_count;
};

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
        uint32_t *pixels;
        unsigned long i;
        unsigned long pixel_count;

        if (display->draw_handler == NULL)
                return;

        pixel_buffer = ply_pixel_buffer_new (display->width, display->height);
        if (pixel_buffer == NULL)
                return;

        display->draw_handler (display->draw_handler_data,
                               pixel_buffer,
                               x,
                               y,
                               width,
                               height,
                               display);

        pixels = ply_pixel_buffer_get_argb32_data (pixel_buffer);
        pixel_count = display->width * display->height;
        for (i = 0; i < pixel_count; i++) {
                if (pixels[i] != 0 && pixels[i] != 0xff000000)
                        display->lit_pixel_count++;
        }

        display->draw_count++;
        ply_pixel_buffer_free (pixel_buffer);
}

void
melstars_test_watch_for_timeout (ply_event_loop_t                *loop,
                                 double                           seconds,
                                 ply_event_loop_timeout_handler_t timeout_handler,
                                 void                            *user_data)
{
        (void) loop;
        (void) seconds;
        (void) timeout_handler;
        (void) user_data;
}

void
melstars_test_stop_watching_for_timeout (ply_event_loop_t                *loop,
                                         ply_event_loop_timeout_handler_t timeout_handler,
                                         void                            *user_data)
{
        (void) loop;
        (void) timeout_handler;
        (void) user_data;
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
                melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);
        }

        interface->display_password (plugin, "Disk password:", 72);
        melstars_test_display_draw_area (&display, 0, 0, display.width, display.height);

        interface->display_normal (plugin);
        melstars_test_display_draw_area (&display, 17, 23, 91, 47);

        interface->hide_splash_screen (plugin, NULL);
        interface->remove_pixel_display (plugin, &display);
        interface->destroy_plugin (plugin);

        return display.draw_count > 0 && display.lit_pixel_count > 0 ? 0 : 6;
}
