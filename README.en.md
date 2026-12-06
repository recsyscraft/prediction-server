# Prediction Server

[中文](README.md) | English

A stateless C++17 batch inference service called by Java RS Engine over gRPC. The initial backend traverses native LightGBM text models without linking the LightGBM C++ library. `InferenceBackend` provides a replacement point for a future ONNX Runtime backend.

The service returns predictions. RS Engine handles candidate ordering, Top K, multi-objective fusion, circuit breaking, and fallback. The caller assembles user, movie, interaction, and context features; this service does not access Redis or Feature Server.

## Quick start

Ubuntu 24.04, with CMake 3.20 or later:

```bash
sudo apt-get update
sudo apt-get install -y cmake g++ make libgrpc++-dev protobuf-compiler-grpc libprotobuf-dev nlohmann-json3-dev python3
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
./build/prediction_server config/models.json 127.0.0.1:50051
```

In another terminal, run `./build/prediction_client 127.0.0.1:50051`. It fetches metadata, sends a synthetic feature row, and checks error codes. It is a contract smoke test, not a movie feature generator.

On macOS, install `cmake grpc protobuf nlohmann-json` with Homebrew before using the same CMake commands.

```bash
docker build -t recsyscraft/prediction-server:dev .
docker run --rm -p 50051:50051 recsyscraft/prediction-server:dev
```

The Docker build runs core and real gRPC integration tests. Local startup defaults to loopback; the container listens on `0.0.0.0`. Current gRPC transport is plaintext for local teaching and controlled internal networks. Production TLS, authentication, and graceful shutdown remain to be implemented.

To build only the inference core without third-party libraries:

```bash
cmake -S . -B build-core -DPREDICTION_BUILD_GRPC=OFF
cmake --build build-core -j2
ctest --test-dir build-core --output-on-failure
```

## Model and feature contract

The included model and schema are copied from the companion `recommender-systems/sample-data/`. A standalone clone runs without training or companion repositories. Training code lives in `recommender-systems/tools/train_rank.py`.

Model `movie_gbdt`, version `v1`, returns **`high_rating_probability`**: high-rating preference probability, trained with `rating >= 4` as positive and low ratings plus sampled unrated movies as negative. It is neither CTR nor a star-rating prediction.

Input has **32 features**, ordered by `feature_names.json` and the model header. Startup validates the schema against the artifact, and requests must supply exactly matching feature names. The training script uses a random 80/20 split; the sample AUC is for demonstration.

Supported models use LightGBM `version=v4`, a single binary sigmoid output, numerical splits, constant leaves, and multiple trees. The backend handles NaN, zero-as-missing, default-left, and sigmoid parameters. Leaf values already include shrinkage and the initial score. Categorical splits, linear trees, random-forest averaging, and other objectives are explicitly rejected. Missing values use FP32 NaN; Inf is rejected. The service does not add normalization, imputation, or clipping absent from training.

See `config/models.json`. Artifact paths resolve relative to the manifest directory. Each model name must have exactly one default version; multiple versions may coexist. Set the optional per-version `output_name` for the binary probability field. It defaults to `high_rating_probability`. An unavailable explicit version returns NOT_FOUND without fallback. All models load, validate, and warm up before the port opens and the standard gRPC Health service becomes available. The registry is an immutable startup snapshot; hot reload and a remote Model Registry are not implemented.

## Layout

| Path | Purpose |
| --- | --- |
| `proto/prediction.proto` | Predict, GetModelMetadata, and Java generation options |
| `include/prediction/backend.h` | Batch input, named outputs, concurrent read-only inference |
| `src/gbdt_backend.cc` | Model file parsing, batch inference, and probability calculation |
| `src/gbdt_tree.cc` | Individual tree validation and traversal |
| `src/model_registry.cc` | Manifest loading, feature schema validation, warmup, and version lookup |
| `src/prediction_rpc_service.cc` | gRPC request validation, inference, deadlines, and overload control |
| `src/server.cc` | Server startup, listener configuration, and health checks |
| `src/client.cc` | C++ example and contract smoke test |
| `models/`, `config/` | Runnable model, schema, and version configuration |
| `tests/` | Core tests, gRPC integration, optional LightGBM comparison |
| `docs/rs-engine-integration.md` | Engine integration and error contract (Chinese) |
| `docs/architecture.md` | Boundaries, initial scope, ONNX evolution (Chinese) |

## Validation

CTest covers sample predictions, invalid shapes and Inf, missing-value paths, invalid splits and cycles, concurrent consistency, and service startup, metadata, predictions, logs, and error codes.

Optional comparison with official LightGBM:

```bash
python3 -m pip install lightgbm==4.7.0 numpy
python3 tests/lightgbm_parity.py ./build/score_rows
```

This compares 1,000 rows for the bundled model and 600 rows each for two freshly trained 15-tree models, including NaN and zero-as-missing, with tolerance `1e-12`. It validates the supported subset, not arbitrary LightGBM artifacts.

Design references: [ranking article](https://github.com/recsyscraft/recommender-articles/blob/HEAD/zh/architecture/14-ranking.md), [companion project](https://github.com/recsyscraft/recommender-systems/blob/HEAD/README.md), and [training script](https://github.com/recsyscraft/recommender-systems/blob/HEAD/tools/train_rank.py). See also the [official gRPC C++ documentation](https://grpc.io/docs/languages/cpp/basics/).

## Contributing and license

Report issues or propose changes through repository Issues and Pull Requests. Build, test, and change requirements are in [CONTRIBUTING.md](CONTRIBUTING.md) (Chinese).

The project uses the [MIT License](LICENSE), with the same notice as RS Engine: Copyright (c) 2026 RecSys Craft. See [THIRD_PARTY.en.md](THIRD_PARTY.en.md) for dependency and model provenance. The model's source license is retained in [LICENSE.source](models/movie_gbdt/v1/LICENSE.source).
