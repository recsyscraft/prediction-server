# 架构与后续扩展

首期路径：gRPC API → 特征顺序/类型/批量校验 → 不可变 Model Registry → InferenceBackend → GBDT 树遍历 → 具名输出封装 / 可选 Feature Log。Health 在加载和预热后随服务启动。GBDT 后端不持有跨请求用户状态，模型内存只读，因此多个请求可并发推理。

`Batch` 是请求级 FP32 row-major 矩阵；`Output` 是 row-major 双精度值与具名输出列表，可扩展到 CTR、dwell 等多目标。当前 movie_gbdt 只有 high_rating_probability。输出维度、数值合法性由 API 层检查。没有业务融合，也未实现概率校准；未来 Result Processor 可绑定每个模型版本的校准参数，日志仍保留原始输出。

## ONNX Runtime 接入步骤

1. 增加 `OnnxBackend : InferenceBackend`，在后端内部封装 Ort::Session 和 Tensor，保持 gRPC 调用方及业务融合边界不变。
2. 扩展 backend 工厂和 manifest schema，配置 ONNX 文件、输入/输出节点名、目标映射、执行 provider 和线程参数。未知 backend 当前启动失败，不提供假实现。
3. 加载时验证 `[batch, num_features]` 动态维度、输入 FP32、输出 shape；执行代表性样本预热，再发布模型实例。不要假设零输入足以覆盖深度模型全部算子。
4. 对每个转换模型独立验证训练框架与 ORT 的输出一致性、算子兼容性、CPU/GPU 性能。GBDT 原生后端继续保留。
5. 深度模型需要 int64 ID、稀疏、多值或序列输入时，新增版本化 typed tensor 输入接口，定义 name/dtype/shape、词表/哈希版本及 padding/mask；不要将大整数 ID 偷塞进 FP32。当前 API 只支持稠密特征深度模型的替换。

## 模型管理与治理演进

开源计划明确第一期不构建模型管理平台。当前 manifest 支持多名称、多版本和默认路由，重启加载；没有管理员 RPC、自动下载、热更新、回滚或版本卸载。

后续热更新应先校验制品与 schema、预热、数值验证，再原子发布含 shared_ptr 的 registry 快照；请求持有快照直至完成，显式实验版本继续保留。切换应与发布策略分离，并预留双版本内存预算。模型下载、校验和发布不能发生在请求路径。

当前 batch 仅为请求内候选批量，没有跨请求动态合批。未来调度器需按模型版本、shape、dtype 和 deadline 分组，使用有界队列、队列等待预算和过载拒绝，避免一个过期请求取消其他有效请求。

首期没有生产 metrics exporter、PSI、特征采样控制、TLS/鉴权、远程 Model Registry 或优雅 drain。生产化需补请求/模型粒度延迟与错误率、加载事件、缺失率、取消和过载指标，以及 SIGTERM 停止接流量后等待在途请求的退出流程。当前错误写 stderr，标准 gRPC Health 提供健康检查。
