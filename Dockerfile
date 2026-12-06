FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends cmake g++ make libgrpc++-dev protobuf-compiler-grpc libprotobuf-dev nlohmann-json3-dev python3 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2 && ctest --test-dir build --output-on-failure
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends libgrpc++-dev libprotobuf-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=build /src/build/prediction_server /app/prediction_server
COPY config /app/config
COPY models /app/models
USER 65532:65532
EXPOSE 50051
ENTRYPOINT ["/app/prediction_server", "/app/config/models.json", "0.0.0.0:50051"]
