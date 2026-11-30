FROM debian:trixie-slim AS base
ARG DEBIAN_MIRROR=deb.debian.org
RUN sed -i "s|deb.debian.org|${DEBIAN_MIRROR}|g" /etc/apt/sources.list.d/debian.sources
FROM base AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ cmake make pkgconf libdrogon-dev libjsoncpp-dev libtrantor-dev uuid-dev zlib1g-dev libpq-dev libsqlite3-dev libbrotli-dev libhiredis-dev libyaml-cpp-dev libmariadb-dev-compat libmariadb-dev libcurl4-openssl-dev libssl-dev && rm -rf /var/lib/apt/lists/*
COPY . /src
RUN cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release && cmake --build /build -j1
FROM base
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libdrogon1t64 libmariadb3 libcurl4t64 && rm -rf /var/lib/apt/lists/*
COPY --from=build /build/fandian /usr/local/bin/fandian
USER 65532:65532
ENTRYPOINT ["/usr/local/bin/fandian"]
