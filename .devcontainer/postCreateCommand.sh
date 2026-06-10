#!/bin/sh
set -eu

git config --global --add safe.directory /workspaces/melstars-boot-animation

if command -v npm >/dev/null 2>&1; then
    npm config set registry http://npm-cache.deva.station:4873
fi

if command -v python3 >/dev/null 2>&1; then
    python3 -m pip config set global.index-url http://pypi-cache.deva.station:3141/root/pypi/+simple/ >/dev/null 2>&1 || true
    python3 -m pip config set global.trusted-host pypi-cache.deva.station >/dev/null 2>&1 || true
fi

if command -v bundle >/dev/null 2>&1; then
    bundle config set --global mirror.https://rubygems.org http://gem-cache.deva.station:9292
fi

if command -v gem >/dev/null 2>&1; then
    gem sources --add http://gem-cache.deva.station:9292 --remove https://rubygems.org/ >/dev/null 2>&1 || true
fi

sh -n debian/postinst debian/postrm
dpkg-parsechangelog --show-field Source >/dev/null

