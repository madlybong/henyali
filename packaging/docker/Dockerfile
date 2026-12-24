# Multi-stage production Docker build for Henyali zero-knowledge server (Debian 12 Bookworm)
FROM node:22-bookworm-slim AS web-builder
RUN corepack enable
WORKDIR /src/web
COPY web/package.json web/pnpm-lock.yaml* ./
RUN pnpm install --frozen-lockfile || pnpm install
COPY web/ ./
RUN pnpm build

FROM debian:bookworm-slim AS cpp-builder
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build git curl zip unzip tar pkg-config \
    perl ca-certificates autoconf automake libtool \
    && rm -rf /var/lib/apt/lists/*

ENV VCPKG_ROOT=/opt/vcpkg
RUN git clone https://github.com/microsoft/vcpkg.git ${VCPKG_ROOT} \
    && git -C ${VCPKG_ROOT} checkout f993fc42532591aeb07328bbe0add868b0629d0f \
    && ${VCPKG_ROOT}/bootstrap-vcpkg.sh -disableMetrics

WORKDIR /src
COPY CMakeLists.txt CMakePresets.json vcpkg.json vcpkg-configuration.json ./
COPY libs/ ./libs/
COPY apps/server-linux/ ./apps/server-linux/
COPY --from=web-builder /src/web/dist ./web/dist

RUN cmake --preset linux-gcc-release \
    -DHENYALI_BUILD_DESKTOP=OFF \
    -DHENYALI_BUILD_TESTS=OFF \
    && cmake --build --preset linux-gcc-release \
    && cmake --install build/linux-gcc-release --prefix /opt/henyali

FROM debian:bookworm-slim AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates \
    && rm -rf /var/lib/apt/lists/* \
    && groupadd --system henyali \
    && useradd --system --gid henyali --no-create-home --home-dir /var/lib/henyali henyali \
    && mkdir -p /var/lib/henyali && chown henyali:henyali /var/lib/henyali && chmod 0700 /var/lib/henyali

COPY --from=cpp-builder /opt/henyali /usr
USER henyali
VOLUME ["/var/lib/henyali"]
EXPOSE 8440
ENTRYPOINT ["/usr/bin/henyali-server", "--host", "0.0.0.0", "--port", "8440", "--data-dir", "/var/lib/henyali", "--web-root", "/usr/share/henyali/web"]
