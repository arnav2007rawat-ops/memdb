FROM debian:12-slim AS build

RUN apt-get update \
    && apt-get install -y --no-install-recommends build-essential cmake \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt ./
COPY app ./app
COPY benchmarks ./benchmarks
COPY include ./include
COPY server ./server
COPY src ./src
COPY tests ./tests

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --target memdb_server --parallel

FROM debian:12-slim AS runtime

WORKDIR /app
COPY --from=build /src/build/memdb_server ./memdb_server
COPY server/test.txt ./server/test.txt
COPY server/dashboard.html ./server/dashboard.html

ENV PORT=8080
ENV TTL_MS=10000

EXPOSE 8080

CMD ["/bin/sh", "-c", "exec ./memdb_server server/test.txt \"${PORT:-8080}\" \"${TTL_MS:-10000}\""]
