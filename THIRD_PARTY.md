# 第三方与模型来源

中文 | [English](THIRD_PARTY.en.md)

## 依赖

构建依赖由 `CMakeLists.txt`、`Dockerfile` 和 `.github/workflows/ci.yml` 记录。gRPC、Protobuf、nlohmann/json、Ubuntu 软件包及可选验证依赖 LightGBM、NumPy 各自的许可证不由本项目 MIT 许可证替代。仓库没有内嵌这些库的源码；生成的 protobuf/gRPC 代码位于构建目录。分发可执行程序或容器时，应保留所分发依赖要求的许可证与声明。

当前推理核心自行解析 LightGBM 文本模型，不链接 LightGBM C++ 库。ONNX Runtime 是计划中的后端，当前没有引入。

## 样例模型

`models/movie_gbdt/v1/model.txt` 和 `feature_names.json` 复制自配套 `recommender-systems/sample-data/`，源仓库采用 MIT 许可，原始许可保留于 [LICENSE.source](models/movie_gbdt/v1/LICENSE.source)。配套训练脚本为 `recommender-systems/tools/train_rank.py`。

源样例评分是按 persona 生成的合成数据，并非实际 MovieLens 用户评分下载。模型输出高评分偏好概率（`rating >= 4`），用于教学与接口验证。本仓库没有包含原始用户评分数据、电影海报或视频。

未来加入真实数据或其他模型时，须记录其来源、训练数据使用条件及分发权限；当前样例许可不能推及其他制品。

项目自身采用 [MIT License](LICENSE)。请继续保留第三方和模型的原始许可与来源声明。
