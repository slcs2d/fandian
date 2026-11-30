FROM ubuntu:24.04 AS build
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends build-essential cmake git ca-certificates libjsoncpp-dev uuid-dev zlib1g-dev libssl-dev libmariadb-dev libcurl4-openssl-dev pkg-config && rm -rf /var/lib/apt/lists/*
RUN git clone --depth 1 --branch v1.9.11 --recurse-submodules --shallow-submodules https://github.com/drogonframework/drogon.git /src/drogon && cmake -S /src/drogon -B /tmp/d -DCMAKE_BUILD_TYPE=Release -DBUILD_CTL=OFF -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DBUILD_ORM=OFF -DBUILD_SHARED_LIBS=OFF && cmake --build /tmp/d -j2 && cmake --install /tmp/d
COPY . /src/app
RUN cmake -S /src/app -B /tmp/app -DCMAKE_BUILD_TYPE=Release && cmake --build /tmp/app -j2
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libcurl4t64 libmariadb3 libjsoncpp25 libuuid1 libssl3t64 zlib1g && rm -rf /var/lib/apt/lists/*
COPY --from=build /tmp/app/fandian /usr/local/bin/fandian
USER 65532:65532
ENTRYPOINT ["/usr/local/bin/fandian"]
