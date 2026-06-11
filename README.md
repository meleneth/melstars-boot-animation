# Melstars Plymouth Theme

`melstars-plymouth-theme` packages a Plymouth boot splash theme inspired by the
original Melstars animation in `melstars.js`.

This project deliberately does not patch the Linux kernel, load a kernel module,
or open `/dev/fb0`, `/dev/dri/*`, or graphics devices directly. Plymouth owns the
early-userspace display path and releases it before the display manager or TTY
takes over.

## Native Plymouth Plugin And Effect Library

The current implementation keeps the Melstars visual effect in a small C
library target, `melstars-effect`. The native Plymouth splash plugin links that
library and gives the theme a framebuffer-style ARGB drawing surface through
Plymouth's renderer API, without opening graphics devices directly:

- rotating 3D star positions based on the original `x/y/z` projection math
- per-view fire/diffusion buffers
- green-to-red palette pixels written into Plymouth pixel buffers
- black background with no branding or GRUB mutation

The same effect library is also used by `melstars-sdl`, an SDL3 viewer for
watching the animation outside the boot path.

The installed theme path is:

```text
/usr/share/plymouth/themes/melstars
```

The installed plugin path is architecture-specific, for example:

```text
/usr/lib/x86_64-linux-gnu/plymouth/melstars.so
```

The installed SDL viewer is:

```text
/usr/bin/melstars-sdl
```

## Build

Use the devcontainer for package work. It already includes the Debian packaging
stack used by this repository, including CMake, Plymouth development headers,
and SDL3 development headers:

```sh
dpkg-buildpackage -us -uc
lintian ../melstars-plymouth-theme_*.changes
```

The `.deb`, `.changes`, `.buildinfo`, `.dsc`, and source tarball are written to
the parent directory.

If the workspace parent is read-only, build from a temporary copy instead:

```sh
rm -rf /tmp/melstars-boot-animation-build
cp -a /workspaces/melstars-boot-animation /tmp/melstars-boot-animation-build
cd /tmp/melstars-boot-animation-build
dpkg-buildpackage -us -uc
lintian /tmp/melstars-plymouth-theme_*.changes
```

This leaves the built package at:

```text
/tmp/melstars-plymouth-theme_0.1.0_amd64.deb
```

For direct CMake development inside the devcontainer:

```sh
cmake -S . -B build -DMELSTARS_BUILD_SDL_VIEWER=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

If SDL3 development headers are not installed on the current host, the
Plymouth plugin and effect tests can still be built locally with:

```sh
cmake -S . -B build -DMELSTARS_BUILD_SDL_VIEWER=OFF -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Install

For the full local rebuild and reinstall loop, run:

```sh
bin/melstars-rebuild-reinstall
```

That script builds from a temporary source copy, optionally runs `lintian`,
installs the resulting package, selects the `melstars` Plymouth theme with
`plymouth-set-default-theme -R`, and runs `melstars-plymouth-check`. It does not
modify GRUB.

Install the package built from this source tree:

```sh
sudo apt install /tmp/melstars-plymouth-theme_0.1.0_amd64.deb
```

When building in a writable parent directory instead of `/tmp`, install the
parent-directory artifact instead:

```sh
sudo apt install ../melstars-plymouth-theme_0.1.0_amd64.deb
```

The maintainer scripts run `update-initramfs -u` after install and after
removal. During `apt install`, the initramfs update may be deferred through the
normal `initramfs-tools` trigger.

Confirm that Plymouth can see the theme:

```sh
plymouth-set-default-theme --list
```

The output should include:

```text
melstars
```

## SDL Viewer

Run the same effect outside Plymouth with:

```sh
melstars-sdl
```

The viewer runs until the window is closed. For long-duration checks with a
fixed exit time:

```sh
melstars-sdl --width 1280 --height 720 --fps 30 --duration 3600
```

## Crash Dumps

The native plugin and SDL viewer install a small userspace crash handler for
`SIGABRT`, `SIGBUS`, `SIGFPE`, `SIGILL`, and `SIGSEGV`. If either process
crashes, it appends a diagnostic dump with the signal, fault address, executable,
command line, CPU registers on x86_64, and a best-effort backtrace.

By default, crash dumps are written to the first writable diagnostic path,
starting with the persistent system log directory:

```text
/var/log/melstars-plymouth-crash.log
```

To rebuild, reinstall, select the theme, rebuild the initramfs, and ensure the
crash log file exists:

```sh
bin/melstars-rebuild-reinstall
sudo install -d -m 0755 /var/log
sudo touch /var/log/melstars-plymouth-crash.log
sudo chmod 0666 /var/log/melstars-plymouth-crash.log
ls -l /var/log/melstars-plymouth-crash.log
```

If `/var/log` is not writable during early boot, the crash dump handler falls
back to:

```text
/run/melstars-plymouth-crash.log
```

If `/run` is also unavailable, it falls back to:

```text
/tmp/melstars-plymouth-crash.log
```

Set `MELSTARS_CRASH_DUMP` to force a specific path while debugging:

```sh
MELSTARS_CRASH_DUMP=/tmp/melstars-crash.log melstars-sdl
```

After reinstalling, `melstars-plymouth-check` verifies that the installed native
plugin contains the crash-context diagnostic marker.

## Manual Activation

This package intentionally does not modify GRUB automatically.

After installing the package, select the theme and rebuild the initramfs:

```sh
sudo plymouth-set-default-theme melstars -R
```

Confirm the selected default theme:

```sh
plymouth-set-default-theme
```

The output should be:

```text
melstars
```

Ensure your kernel command line includes:

```text
quiet splash
```

On Debian systems using GRUB, that is usually configured manually in:

```text
/etc/default/grub
```

Then run:

```sh
sudo update-grub
```

Reboot. On a Debian system with KMS/amdgpu and Plymouth enabled, the Melstars
animation should appear during boot. Plymouth should exit normally before the
display manager or TTY takes control.

## Boot Hold

The package also installs and enables `melstars-plymouth-hold.service`. The
service runs before `plymouth-quit.service`, so the Melstars animation remains
visible for a short warm-up window while local services settle.

The default hold behavior is:

- hold for at least 8 seconds
- stop early after that when Docker/containerd are active, Docker responds,
  Docker containers have moved past initial startup, and detected KIND node
  containers are either running or in an error/stopped state
- treat Docker containers in `created` or `restarting`, and containers whose
  health check is still `starting`, as still warming up
- stop after 120 seconds even if a check never becomes ready
- never fail the boot if a tool such as Docker, KIND, or `kubectl` is absent

Tune it in:

```text
/etc/default/melstars-plymouth-hold
```

Useful settings:

```sh
MELSTARS_BOOT_HOLD_MIN_SECONDS=12
MELSTARS_BOOT_HOLD_MAX_SECONDS=90
MELSTARS_BOOT_HOLD_WAIT_DOCKER_CONTAINERS=1
MELSTARS_BOOT_HOLD_WAIT_KUBERNETES=auto
MELSTARS_BOOT_HOLD_KUBECONFIG=/home/your-user/.kube/config
MELSTARS_BOOT_HOLD_KUBECTL_CONTEXT=kind-devastation
```

Disable the hold without uninstalling the theme:

```sh
sudo systemctl disable melstars-plymouth-hold.service
```

## Troubleshooting

If the package installs and `sudo plymouth-set-default-theme melstars -R`
finishes, but the animation still does not appear at boot, run:

```sh
melstars-plymouth-check
```

The checker confirms the common boot-chain requirements:

- the Melstars theme files are installed
- the Melstars native Plymouth plugin is installed
- Plymouth's selected default theme is `melstars`
- the running kernel command line contains `splash` and does not disable Plymouth
- the current initramfs contains the Melstars theme files
- the current initramfs contains the Melstars native plugin when that can be
  verified

The most common fix is to add `quiet splash` to the boot loader command line,
then rebuild the boot loader configuration and initramfs:

```sh
sudo update-grub
sudo plymouth-set-default-theme melstars -R
```

If the checks pass but the theme is still not visible, the boot may simply be
too fast or the display stack may take over immediately. In that case, inspect
the current boot logs for Plymouth activity:

```sh
journalctl -b | grep -i plymouth
```

## Files Installed

- `/usr/share/plymouth/themes/melstars/melstars.plymouth`
- `/usr/lib/<multiarch>/plymouth/melstars.so`
- `/usr/bin/melstars-sdl`
- `/usr/bin/melstars-plymouth-check`
- `/usr/bin/melstars-plymouth-hold`
- `/etc/default/melstars-plymouth-hold`
- `/usr/lib/systemd/system/melstars-plymouth-hold.service`
