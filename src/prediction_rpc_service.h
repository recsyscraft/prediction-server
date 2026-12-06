#pragma once

#include <atomic>

#include "prediction.grpc.pb.h"

namespace prediction {

namespace api = recsyscraft::prediction::v1;

class ModelRegistry;

class PredictionRpcService final : public api::PredictionService::Service {
   public:
    explicit PredictionRpcService(const ModelRegistry& registry) : registry_(registry) {}

    grpc::Status GetModelMetadata(grpc::ServerContext* ctx, const api::ModelSelector* req,
                                  api::ModelMetadata* out) override;
    grpc::Status Predict(grpc::ServerContext* ctx, const api::PredictRequest* req,
                         api::PredictResponse* out) override;

   private:
    static constexpr int kMaxBatch = 1024;
    static constexpr int kMaxInflight = 32;

    const ModelRegistry& registry_;
    std::atomic<int> inflight_{0};
};

}  // namespace prediction
