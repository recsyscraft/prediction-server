# Third-party Notices and Model Provenance

[中文](THIRD_PARTY.md) | English

## Dependencies

Build dependencies are recorded in `CMakeLists.txt`, `Dockerfile`, and `.github/workflows/ci.yml`. gRPC, Protobuf, nlohmann/json, Ubuntu packages, and the optional LightGBM and NumPy validation dependencies retain their own licenses. The project's MIT license does not replace them. Their source code is not vendored here; generated protobuf/gRPC code stays in the build directory. Binary and container distributions must retain the notices required by the dependencies they distribute.

The inference core parses LightGBM text models itself without linking the LightGBM C++ library. ONNX Runtime is a planned backend and is not currently included.

## Sample model

`models/movie_gbdt/v1/model.txt` and `feature_names.json` are copied from the companion `recommender-systems/sample-data/` directory. That repository uses MIT; its original license is retained in [LICENSE.source](models/movie_gbdt/v1/LICENSE.source). The companion training script is `recommender-systems/tools/train_rank.py`.

The source sample ratings are synthetic, generated from personas, rather than a download of actual MovieLens user ratings. The model predicts high-rating preference probability (`rating >= 4`) for teaching and interface validation. This repository contains no raw user ratings, movie posters, or videos.

Future datasets or models require their own provenance, training-data terms, and redistribution permissions. The current sample license does not establish permission for other artifacts.

The project itself uses the [MIT License](LICENSE). Retain original third-party and model licenses and provenance notices.
