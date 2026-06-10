FROM debian:trixie

ARG APT_PROXY=http://apt-cache.deva.station:3142
ARG USERNAME=codex
ARG USER_UID=1000
ARG USER_GID=1000

ENV DEBIAN_FRONTEND=noninteractive

RUN set -eux; \
    printf 'Acquire::http::Proxy "%s";\nAcquire::https::Proxy "DIRECT";\n' "$APT_PROXY" > /etc/apt/apt.conf.d/01devastation-proxy; \
    apt-get update; \
    apt-get install -y --no-install-recommends \
      apt-utils \
      bash-completion \
      build-essential \
      ca-certificates \
      cmake \
      curl \
      debhelper \
      devscripts \
      dh-make \
      dnsutils \
      dpkg-dev \
      equivs \
      fakeroot \
      file \
      git \
      initramfs-tools \
      iproute2 \
      less \
      libevdev-dev \
      libplymouth-dev \
      libsdl3-dev \
      libudev-dev \
      libxkbcommon-dev \
      lintian \
      locales \
      make \
      man-db \
      nano \
      pkg-config \
      plymouth \
      plymouth-label \
      procps \
      shellcheck \
      sudo \
      vim-tiny; \
    rm -rf /var/lib/apt/lists/*

RUN set -eux; \
    groupadd --gid "$USER_GID" "$USERNAME"; \
    useradd --uid "$USER_UID" --gid "$USER_GID" -m -s /bin/bash "$USERNAME"; \
    printf '%s ALL=(ALL) NOPASSWD:ALL\n' "$USERNAME" > /etc/sudoers.d/90-codex; \
    chmod 0440 /etc/sudoers.d/90-codex

USER ${USERNAME}
WORKDIR /workspaces/melstars-boot-animation
