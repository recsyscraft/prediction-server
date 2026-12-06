# 贡献与测试

欢迎通过 Issue 报告问题、讨论设计，通过 Pull Request 提交改进。开始前请阅读 [README](README.md)、[架构说明](docs/architecture.md) 和 [RS Engine 接入契约](docs/rs-engine-integration.md)。

## 环境与验证

使用 C++17 和 CMake 3.20 或更新版本。完整服务需要 gRPC、Protobuf、nlohmann/json 和 Python 3；Ubuntu 依赖安装命令见 README。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

仅修改推理核心时，可先运行无第三方依赖的核心测试：

```bash
cmake -S . -B build-core -DPREDICTION_BUILD_GRPC=OFF
cmake --build build-core -j2
ctest --test-dir build-core --output-on-failure
```

更改模型解析、缺失值或预测计算时，还应运行 LightGBM 差分验证。当前 CI 使用 LightGBM 4.7.0：

```bash
python3 -m pip install lightgbm==4.7.0 numpy
python3 tests/lightgbm_parity.py ./build/score_rows
```

完整 CTest 包含启动真实 gRPC 服务的测试，需要允许本机回环端口监听。

## 变更要求

- PR 说明触发问题、修改后的行为、验证结果和实际限制。Bug 报告附上复现步骤、操作系统、编译器、构建命令和相关日志，移除敏感数据。
- 保持推理后端并发只读、模型注册快照不可变。服务输出 prediction，排序与降级由调用方负责。
- 更改协议、模型配置或特征契约时，同步更新样例和接入文档；不要静默回退版本或接受错列特征。
- 为行为变化补充有意义的测试；模型解析覆盖不支持格式的明确拒绝，以及 NaN、零缺失和并发一致性。
- 不提交生成代码、构建目录、凭据、真实用户数据或来源不明的模型。新增第三方资产时记录来源与授权，保留原始声明。

项目采用 [MIT License](LICENSE)，提交的贡献按此许可授权。第三方依赖与样例模型说明见 [THIRD_PARTY.md](THIRD_PARTY.md)。请保持交流尊重、具体，并围绕问题本身展开。
