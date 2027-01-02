# The dedicated server of ValEngine. Nothing of VALORANT is in the image: the maps come in /data, written by the game of whoever runs it.
# It is built from the root of the repository:  docker build -f server/Dockerfile .
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ cmake make && rm -rf /var/lib/apt/lists/*
WORKDIR /code
COPY server server
COPY src src
COPY tests/net_tests.cpp tests/room_tests.cpp tests/weapon_stats.txt tests/
RUN cmake -S server -B /build -DCMAKE_BUILD_TYPE=Release && cmake --build /build -j "$(nproc)" && ctest --test-dir /build --output-on-failure && strip /build/valengine-server

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libstdc++6 && rm -rf /var/lib/apt/lists/* \
  && groupadd -g 10001 game && useradd -u 10001 -g game -M -s /usr/sbin/nologin game && mkdir /data /drills
COPY --from=build /build/valengine-server /usr/local/bin/valengine-server
USER 10001:10001
ENV PORT=27015 DATA_DIR=/data DRILLS_DIR=/drills
VOLUME /data
EXPOSE 27015/udp
STOPSIGNAL SIGTERM
HEALTHCHECK --interval=30s --timeout=4s --start-period=90s --retries=3 CMD ["valengine-server", "--health"]
ENTRYPOINT ["valengine-server"]
