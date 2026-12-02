# syntax=docker/dockerfile:1.7
#
# Commit image for Cutter (Qt6 GUI front end of rizin). Builds the static cutter_app library with
# bundled rizin (the ./rizin submodule, built by upstream's cmake/BundledRizin.cmake via meson) and
# links the libFuzzer harnesses in mayhem/fuzz against it.
#
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile --build-arg COMMIT=$(git rev-parse HEAD) -t cutter .
# (the checkout needs its submodules: git submodule update --init --recursive)
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# Qt6 (Core Widgets Gui Svg Network Core5Compat SvgWidgets OpenGLWidgets + Test for the unit suite),
# the offscreen QPA plugin, and meson for the bundled rizin build.
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
        qt6-base-dev qt6-base-private-dev qt6-svg-dev qt6-5compat-dev libqt6opengl6-dev \
        qt6-qpa-plugins libgl-dev meson ninja-build pkg-config python3 fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

# rizin's meson build pulls its subprojects (capstone, tree-sitter, zlib, ...) from the network at
# configure time. Fetch them once here, at the revisions pinned by the rizin submodule's .wrap files,
# so build.sh (and the air-gapped PATCH re-run) configures offline. They land inside the rizin
# submodule, which `git clean -ffdX` on this repo does not touch.
RUN cd rizin && meson subprojects download

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
