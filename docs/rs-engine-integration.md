# RS Engine 接入契约

接口定义为 `proto/prediction.proto`，包 `recsyscraft.prediction.v1`。Java 生成包为 `org.recsyscraft.recommender.prediction.v1`，使用 protobuf Java 和 grpc-java 插件生成 `PredictionServiceGrpc`。RS Engine 的 `online` profile 使用此协议，运行方式见[在线接入指南](https://github.com/recsyscraft/rs-engine/blob/HEAD/docs/p8-movielens-online.md)。

1. Engine 启动/版本变更时调用 `GetModelMetadata`，缓存 `(name, resolved version)` 的列顺序；当前 online 模式使用启动配置选择模型名称与版本。
2. Feature Processor 对每个电影按训练脚本拼成 32 维 FP32 行，电影 ID 映射为 `item_id`，用户 ID 使用 `uid`。缺失按模型训练口径表示为 NaN。不能将电影 genre/年代等原始字符串直接当数值发送。
3. `PredictRequest` 包含 request_id、model、完整 feature_names、候选列表、可选 uid / include_feature_log。版本为空选择默认版本；实验建议显式固定版本。
4. 调用设置截止时间（例如 50ms，按实际压测调整），复用 Channel / Stub；每批 1..1024 条，ID 非空且唯一，请求/响应最多 4MiB。
5. 响应保持候选顺序，回传真实模型版本。读取 `predictions["high_rating_probability"]`，Engine 再执行融合、Top K 和重排；不能把该值与 CTR 混用。
6. `include_feature_log=true` 返回模型使用的特征快照及原始预估值；request_id 和真实版本在响应顶层，列名来自元数据。当前推理后端没有校准步骤，predictions 与 raw_predictions 相同。

Java 调用形态（先按项目依赖生成 stub）：

```java
import org.recsyscraft.recommender.prediction.v1.Candidate;
import org.recsyscraft.recommender.prediction.v1.ModelSelector;
import org.recsyscraft.recommender.prediction.v1.PredictRequest;
import org.recsyscraft.recommender.prediction.v1.PredictionServiceGrpc;
import java.util.concurrent.TimeUnit;

var stub = PredictionServiceGrpc.newBlockingStub(channel);
var selector = ModelSelector.newBuilder().setName("movie_gbdt").setVersion("v1").build();
var metadata = stub.withDeadlineAfter(2, TimeUnit.SECONDS).getModelMetadata(selector);
// features 来自 Engine Feature Processor，长度和顺序严格遵循 metadata。
var request = PredictRequest.newBuilder()
    .setRequestId(requestId).setUid(uid).setModel(selector)
    .addAllFeatureNames(metadata.getFeatureNamesList())
    .addCandidates(Candidate.newBuilder().setItemId(movieId).addAllFeatures(features))
    .build();
var response = stub.withDeadlineAfter(50, TimeUnit.MILLISECONDS).predict(request);
```

| gRPC 状态 | 含义 / Engine 处理 |
| --- | --- |
| INVALID_ARGUMENT | 空 request_id、非法批量、重复/空 ID、维度/顺序错误、Inf；修正拼装，禁止盲目重试 |
| NOT_FOUND | 模型或版本不存在；检查实验发布配置 |
| RESOURCE_EXHAUSTED | 并发推理达到上限或传输消息超限；执行降级，避免重试风暴 |
| DEADLINE_EXCEEDED / CANCELLED | 截止时间已过或客户端取消。Engine 的 RPC 局部超时可降级，全局超时直接失败 |
| INTERNAL / UNAVAILABLE | 后端错误或服务不可用。Engine 仅对 UNAVAILABLE 执行此类降级 |

服务在校验前、推理前、推理后和返回前检查截止时间。已执行的树遍历不强制中断；跨请求动态合批、队列调度尚未实现。最大活跃推理 32，gRPC 同步 poller 2..16；这不是对传输层排队量的完整保证。元数据握手应缓存，不在每次推荐请求里额外调用。
