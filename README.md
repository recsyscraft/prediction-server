# Prediction Server

中文 | [English](README.en.md)

C++17 无状态批量推理服务，通过 gRPC 供 Java RS Engine 调用。第一期实现 LightGBM 原生文本模型的轻量树遍历，不依赖 LightGBM C++ 库；`InferenceBackend` 隔离推理后端，为 ONNX Runtime 留出替换点。

服务只输出 prediction；候选排序、Top K、多目标融合、熔断和降级由 RS Engine 负责。用户、电影、交叉、上下文特征由 Engine 获取并拼装，服务不访问 Redis / Feature Server。

## 快速启动

Ubuntu 24.04：

```bash
sudo apt-get update
sudo apt-get install -y cmake g++ make libgrpc++-dev protobuf-compiler-grpc libprotobuf-dev nlohmann-json3-dev python3
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
./build/prediction_server config/models.json 127.0.0.1:50051
```

另一个终端运行 `./build/prediction_client 127.0.0.1:50051`。客户端获取模型元数据，发送一条合成特征用于 smoke test，并检查错误码；不是电影特征生成器。

macOS 可先用 Homebrew 安装 `cmake grpc protobuf nlohmann-json`，再执行相同的 CMake 构建步骤。

Docker：

```bash
docker build -t recsyscraft/prediction-server:dev .
docker run --rm -p 50051:50051 recsyscraft/prediction-server:dev
```

Docker 构建包含核心测试和真实 gRPC 服务/客户端集成测试。默认本机启动只监听 loopback；容器监听 `0.0.0.0`。当前使用明文 gRPC，适用于本地教学和受控内部网络；生产 TLS、鉴权和优雅退出需另行实现。

仅构建无第三方依赖的推理核心：

```bash
cmake -S . -B build-core -DPREDICTION_BUILD_GRPC=OFF
cmake --build build-core -j2
ctest --test-dir build-core --output-on-failure
```

## 模型与特征契约

自带模型和 schema 复制自 `../recommender-systems/sample-data/`，可以直接运行，无需训练。训练脚本为 `../recommender-systems/tools/train_rank.py`。模型名称 `movie_gbdt`、版本 `v1`，输出字段为 **`high_rating_probability`**，含义为高评分偏好概率（训练目标 `rating >= 4`，低评分及采样未评分电影为负样本），不能当成 CTR 或预测星级使用。

输入 **32 维**，顺序以 `feature_names.json` 和模型头部 `feature_names` 为准。启动时校验 schema 与制品一致，调用时要求传入完全一致的 feature_names，避免同维度错列。训练脚本使用随机 80/20 划分，样例 AUC 用于教学演示。

支持 LightGBM `version=v4`、单输出 binary sigmoid、数值 split、常量叶子、多棵树。正确处理 NaN / zero-as-missing、default-left 和 sigmoid 参数；叶子值已包含 shrinkage 与初始分，不再乘 learning rate。分类 split、linear tree、随机森林平均输出和其他 objective 明确拒绝。缺失用 FP32 NaN 表示，Inf 拒绝；不在服务里添加与训练不一致的归一化、填充或裁剪规则。

配置见 `config/models.json`：模型路径相对于 manifest 所在目录解析，每个名称必须恰有一个 default，可并存多个版本。每个版本可在清单中用 `output_name` 指定单个二分类概率字段，缺省为 `high_rating_probability`。显式版本不存在返回 NOT_FOUND，不自动回退。所有模型加载、校验、预热成功后才开放端口并提供 gRPC 标准 Health 服务。第一期 registry 为启动时不可变快照，**尚未实现热更新或远程 Model Registry**。

## 项目结构

| 路径 | 职责 |
| --- | --- |
| `proto/prediction.proto` | Predict、GetModelMetadata 及 Java 生成选项 |
| `include/prediction/backend.h` | Batch、具名多目标 Output、并发只读推理接口 |
| `src/gbdt_backend.cc` | 模型文件解析、批量推理与概率计算 |
| `src/gbdt_tree.cc` | 单棵树的结构校验与遍历 |
| `src/model_registry.cc` | 模型清单加载、特征契约校验、预热和版本查找 |
| `src/prediction_rpc_service.cc` | gRPC 请求校验、推理调度、截止时间与过载控制 |
| `src/server.cc` | 服务启动、监听配置和健康检查 |
| `src/client.cc` | C++ 调用示例及契约 smoke test |
| `models/`、`config/` | 可运行样例制品、特征 schema、版本配置 |
| `tests/` | 核心测试、gRPC 集成测试、可选 LightGBM 数值对比 |
| `docs/rs-engine-integration.md` | RS Engine 接入与错误处理契约 |
| `docs/architecture.md` | 模块边界、首期范围及 ONNX 演进 |

## 验证

`ctest` 覆盖真实样例树输出、非法 shape/Inf、缺失值路径、非法 split/环、并发一致性，以及服务启动、元数据、预测、日志和错误码。

可选官方 LightGBM 差分验证（Python 环境安装 `lightgbm numpy`）：

```bash
python3 tests/lightgbm_parity.py ./build/score_rows
```

比较自带模型的 1000 行，以及重新训练的两组 15 棵树模型各 600 行（含 NaN 与零缺失），容差 `1e-12`。这验证当前支持的模型子集，不代表任意 LightGBM 制品均兼容。

设计来源：[排序技术文章](https://github.com/recsyscraft/recommender-articles/blob/HEAD/zh/architecture/14-ranking.md)、[配套项目](https://github.com/recsyscraft/recommender-systems/blob/HEAD/README.md)、[训练代码](https://github.com/recsyscraft/recommender-systems/blob/HEAD/tools/train_rank.py)。gRPC 接入参考[官方 C++ 文档](https://grpc.io/docs/languages/cpp/basics/)。

独立克隆本仓库即可运行自带模型。

## 贡献与许可

问题与改进建议可通过仓库 Issue / Pull Request 提交，构建、测试和变更要求见 [CONTRIBUTING.md](CONTRIBUTING.md)。

项目采用 [MIT License](LICENSE)，版权声明与 RS Engine 一致：Copyright (c) 2026 RecSys Craft。第三方依赖及样例模型来源见 [THIRD_PARTY.md](THIRD_PARTY.md)，模型源许可证保留在 [LICENSE.source](models/movie_gbdt/v1/LICENSE.source)。
