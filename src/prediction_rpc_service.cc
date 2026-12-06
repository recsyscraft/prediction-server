#include "prediction_rpc_service.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <stdexcept>

#include "model_registry.h"
#include "prediction/logger.h"

namespace prediction {
namespace {

grpc::Status CheckContext(grpc::ServerContext* ctx) {
    if (std::chrono::system_clock::now() >= ctx->deadline()) {
        return {grpc::StatusCode::DEADLINE_EXCEEDED, "deadline exceeded"};
    }

    if (ctx->IsCancelled()) {
        return {grpc::StatusCode::CANCELLED, "request cancelled"};
    }

    return grpc::Status::OK;
}

}  // namespace

grpc::Status PredictionRpcService::GetModelMetadata(grpc::ServerContext* ctx,
                                                    const api::ModelSelector* req,
                                                    api::ModelMetadata* out) {
    auto status = CheckContext(ctx);
    if (!status.ok()) {
        return status;
    }

    const auto* model = registry_.Find(req->name(), req->version());
    if (!model) {
        return {grpc::StatusCode::NOT_FOUND, "model/version not found"};
    }

    out->set_name(model->name);
    out->set_version(model->version);
    out->set_backend(model->backend);

    for (const auto& name : model->engine->feature_names()) {
        out->add_feature_names(name);
    }

    for (const auto& name : model->output_names) {
        out->add_output_names(name);
    }
    out->set_max_batch_size(kMaxBatch);

    return grpc::Status::OK;
}

grpc::Status PredictionRpcService::Predict(grpc::ServerContext* ctx, const api::PredictRequest* req,
                                           api::PredictResponse* out) {
    auto status = CheckContext(ctx);
    if (!status.ok()) {
        return status;
    }

    const auto* model = registry_.Find(req->model().name(), req->model().version());
    if (!model) {
        return {grpc::StatusCode::NOT_FOUND, "model/version not found"};
    }

    if (req->request_id().empty() || req->candidates_size() == 0 ||
        req->candidates_size() > kMaxBatch) {
        return {grpc::StatusCode::INVALID_ARGUMENT, "request_id and 1..1024 candidates required"};
    }

    auto& names = model->engine->feature_names();
    if (static_cast<std::size_t>(req->feature_names_size()) != names.size() ||
        !std::equal(names.begin(), names.end(), req->feature_names().begin())) {
        return {grpc::StatusCode::INVALID_ARGUMENT, "feature_names must match metadata exactly"};
    }

    // Bounded active work. gRPC transport and worker pools remain separate controls.
    if (inflight_.fetch_add(1) >= kMaxInflight) {
        inflight_.fetch_sub(1);
        return {grpc::StatusCode::RESOURCE_EXHAUSTED, "inference capacity reached"};
    }

    struct Guard {
        std::atomic<int>& counter;
        ~Guard() { --counter; }
    } guard{inflight_};

    prediction::Batch batch{static_cast<std::size_t>(req->candidates_size()), names.size(), {}};
    batch.values.reserve(batch.rows * batch.columns);
    std::set<std::string> ids;

    for (const auto& candidate : req->candidates()) {
        if (candidate.item_id().empty() || !ids.insert(candidate.item_id()).second ||
            static_cast<std::size_t>(candidate.features_size()) != names.size()) {
            return {grpc::StatusCode::INVALID_ARGUMENT, "invalid item_id or feature dimension"};
        }

        for (float v : candidate.features()) {
            if (std::isinf(v)) {
                return {grpc::StatusCode::INVALID_ARGUMENT, "infinite feature"};
            }
            batch.values.push_back(v);
        }
    }

    status = CheckContext(ctx);
    if (!status.ok()) {
        return status;
    }

    try {
        const auto result = model->engine->Predict(batch);
        status = CheckContext(ctx);
        if (!status.ok()) {
            return status;
        }

        if (result.names != model->output_names ||
            result.values.size() != batch.rows * result.names.size()) {
            throw std::runtime_error("backend output shape mismatch");
        }

        for (double v : result.values) {
            if (!std::isfinite(v)) {
                throw std::runtime_error("non-finite prediction");
            }
        }

        out->set_request_id(req->request_id());
        out->set_model_name(model->name);
        out->set_model_version(model->version);

        for (std::size_t i = 0; i < batch.rows; ++i) {
            auto* row = out->add_predictions();
            row->set_item_id(req->candidates(static_cast<int>(i)).item_id());

            for (std::size_t j = 0; j < result.names.size(); ++j) {
                (*row->mutable_predictions())[result.names[j]] =
                    result.values[i * result.names.size() + j];
            }

            if (req->include_feature_log()) {
                auto* log = out->add_feature_log();
                log->set_item_id(row->item_id());
                *log->mutable_features() = req->candidates(static_cast<int>(i)).features();
                *log->mutable_raw_predictions() = row->predictions();
            }
        }

        return CheckContext(ctx);
    } catch (const std::exception& e) {
        prediction::Logger::Error("prediction backend failed: ", e.what());
        out->Clear();
        return {grpc::StatusCode::INTERNAL, "inference failed"};
    }
}

}  // namespace prediction
