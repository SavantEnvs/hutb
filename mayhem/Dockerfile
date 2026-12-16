# syntax=docker/dockerfile:1.7
#
# Commit image for OpenHUTB/hutb (a CARLA fork). Only LibCarla builds without Unreal Engine;
# mayhem/build.sh compiles its OpenDRIVE parser/road map/mesh code and the msgpack RPC types
# straight from source (upstream's own build downloads and builds ~10 third-party libraries).
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# Boost (header-only parts LibCarla uses) and googletest (upstream's unit tests) from apt.
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends libboost-dev libboost-filesystem-dev libgtest-dev libpng-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*

# rpclib (CARLA's fork, branch carla-callbacks, the revision upstream's Setup.sh fetches): only its
# headers are needed (carla/MsgPack.h -> rpc/msgpack.hpp, the clmdep_msgpack namespace).
ARG RPCLIB_REV=f7e1d73ebe3a2676b1fe46453e32e6aa71be35cf
ARG RPCLIB_SHA256=4dfe7a0445fd4343d70cb309409beb3b9689b4b2a9d977ff0f0cff6846f1c325
RUN d=/opt/toolchains/deps/rpclib-${RPCLIB_REV} && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/rpclib.tgz https://github.com/carla-simulator/rpclib/archive/${RPCLIB_REV}.tar.gz \
 && echo "${RPCLIB_SHA256}  /tmp/rpclib.tgz" | sha256sum -c - \
 && tar -xzf /tmp/rpclib.tgz --strip-components=1 -C "$d/src" \
 && ln -s src/include "$d/include" \
 && sed -i s/"3.9.0"/"3.5.0"/g "$d/src/CMakeLists.txt" \
 && cmake -S "$d/src" -B /tmp/rpclib-build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS="-g -gdwarf-3 -fPIC" \
      -DRPCLIB_BUILD_TESTS=OFF -DRPCLIB_BUILD_EXAMPLES=OFF \
 && ninja -C /tmp/rpclib-build rpc && mkdir -p "$d/lib" && cp /tmp/rpclib-build/librpc.a "$d/lib/" \
 && ln -s "$d" /opt/toolchains/deps/rpclib \
 && rm -rf /tmp/rpclib.tgz /tmp/rpclib-build && chmod -R a+rX "$d"

# Recast & Detour (CARLA's fork, branch carla, as upstream's Setup.sh builds it): carla::nav::Navigation
# loads the server's navmesh binary into a dtNavMesh. A prebuilt, uninstrumented dependency (-gdwarf-3).
ARG RECAST_REV=e23d9199687d8032b8163c4cb1cb9c8f0bc38fbe
ARG RECAST_SHA256=9b974e7fd61596b8634f70c2e5e4e133659ddc9ac014c97e67aed1f75496aabe
RUN d=/opt/toolchains/deps/recast-${RECAST_REV} && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/recast.tgz https://github.com/carla-simulator/recastnavigation/archive/${RECAST_REV}.tar.gz \
 && echo "${RECAST_SHA256}  /tmp/recast.tgz" | sha256sum -c - \
 && tar -xzf /tmp/recast.tgz --strip-components=1 -C "$d/src" \
 && cmake -S "$d/src" -B /tmp/recast-build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS="-std=c++14 -g -gdwarf-3 -fPIC" -DCMAKE_INSTALL_PREFIX="$d" \
      -DRECASTNAVIGATION_DEMO=OFF -DRECASTNAVIGATION_TESTS=OFF -DRECASTNAVIGATION_EXAMPLES=OFF \
 && ninja -C /tmp/recast-build install && rm -rf /opt/toolchains/Util \
 && ln -s "$d" /opt/toolchains/deps/recast \
 && rm -rf /tmp/recast.tgz /tmp/recast-build && chmod -R a+rX "$d"
# opendrive-test-files 0.1.4 (the content upstream's Util/BuildTools/Check.sh clones into
# LIBCARLA_TEST_CONTENT_FOLDER): Town01-07.xodr, read by upstream's test/client/test_opendrive.cpp.
ARG ODTEST_REV=5929b67cc414b611b701ad251fe1e6d30f465bba
ARG ODTEST_SHA256=4f3b73c6199f968b2a323e799385c1c49210b2824c6662a97b1a5726c60694f2
RUN d=/opt/toolchains/deps/opendrive-test-files-0.1.4 && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/odtest.tgz https://github.com/carla-simulator/opendrive-test-files/archive/${ODTEST_REV}.tar.gz \
 && echo "${ODTEST_SHA256}  /tmp/odtest.tgz" | sha256sum -c - \
 && tar -xzf /tmp/odtest.tgz --strip-components=1 -C "$d/src" \
 && ln -s "$d" /opt/toolchains/deps/opendrive-test-files \
 && rm -f /tmp/odtest.tgz && chmod -R a+rX "$d"

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
