# Native Plymouth Plugin

This directory contains the native Melstars Plymouth splash plugin, the shared
effect implementation used by that plugin, and the SDL3 viewer.

`melstars-effect.c` ports the `melstars.js` animation into a reusable C library
target:

- per-display flame buffer
- `FLAMEPIX` palette
- rotating 3D star projection
- neighbor-average fade/diffusion pass

`melstars-plugin.c` adapts that ARGB buffer to Plymouth and keeps
Plymouth-specific message/password overlays in the plugin. `melstars-sdl.c`
uses the same effect target to render a resizable SDL3 preview window.

It deliberately does not open `/dev/fb0`, `/dev/dri/*`, or any graphics device.
Plymouth owns the KMS/framebuffer path and calls this module with a
`ply_pixel_buffer_t` drawing surface.
