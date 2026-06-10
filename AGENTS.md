# AGENTS.md

## Project Goal

This repository builds `melstars-plymouth-theme`, a Debian package for a
Plymouth boot splash theme. Keep the architecture inside Plymouth: do not patch
the kernel, write a kernel module, or open `/dev/fb0`, `/dev/dri/*`, or graphics
devices directly.

## Devcontainer

Use the devcontainer for package work. It installs the Debian packaging stack
needed for this repo:

- `debhelper` / debhelper compat 13
- `cmake`
- `devscripts`
- `dpkg-dev`
- `fakeroot`
- `lintian`
- `plymouth`
- `libplymouth-dev`
- `plymouth-label`
- `libsdl3-dev`
- `initramfs-tools`

The devcontainer intentionally relaxes its runtime profile because package
builds and Plymouth tooling are a poor fit for the default restricted sandbox:

- privileged container
- host networking
- `seccomp=unconfined`
- `apparmor=unconfined`
- `SYS_ADMIN` and `SYS_PTRACE`
- passwordless sudo for the `codex` user

## Local deva.station Mirrors

Use the local mirrors when installing dependencies or fetching package-manager
content:

- apt proxy: `http://apt-cache.deva.station:3142`
- apt HTTPS: direct, not proxied
- npm registry: `http://npm-cache.deva.station:4873`
- pip index: `http://pypi-cache.deva.station:3141/root/pypi/+simple/`
- RubyGems source: `http://gem-cache.deva.station:9292`

The devcontainer pins known host entries for those names so builds still work
when container DNS does not inherit the host's deva.station resolution.

## Sandbox Workarounds

The managed Codex sandbox can read this repo and write inside it, but it blocks
or complicates several normal Debian-package operations.

- `dpkg-buildpackage` writes artifacts to the parent directory by default. In the
  sandbox, `/home/meleneth/code` may be read-only even when the repo itself is
  writable. Run full package builds inside the devcontainer, or from `/tmp` when
  only `dpkg-source -b` is needed.
- `sudo` is non-interactive in the sandbox and often fails with `a terminal is
  required to read the password`. Do not treat that as a package bug. Use the
  devcontainer for privileged checks, where the `codex` user has passwordless
  sudo.
- Network access from the sandbox may be restricted. If apt/npm/pip/gem fetches
  fail in the sandbox, retry inside the devcontainer so host networking and the
  deva.station mirrors are available.
- Plymouth runtime display testing requires a real boot path or an explicitly
  prepared host/session. In the sandbox, limit validation to packaging checks,
  maintainer-script syntax, source generation, and static theme review.

## Useful Commands

Inside the devcontainer:

```sh
dpkg-buildpackage -us -uc
lintian ../melstars-plymouth-theme_*.changes
sudo apt install ../melstars-plymouth-theme_0.1.0_amd64.deb
sudo plymouth-set-default-theme melstars -R
melstars-sdl --width 1280 --height 720 --duration 3600
```

Do not modify GRUB automatically. The README documents manual `quiet splash`
activation.
