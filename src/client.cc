#include <grpcpp/grpcpp.h>

#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "prediction.grpc.pb.h"
#include "prediction/logger.h"

namespace api = recsyscraft::prediction::v1;

int main(int argc, char** argv) {
    auto stub = api::PredictionService::NewStub(grpc::CreateChannel(
        argc > 1 ? argv[1] : "127.0.0.1:50051", grpc::InsecureChannelCredentials()));

    api::ModelSelector selector;
    selector.set_name("movie_gbdt");
    api::ModelMetadata metadata;
    grpc::ClientContext meta_ctx;
    meta_ctx.set_deadline(std::chrono::system_clock::now() + std::chrono::seconds(2));
    auto status = stub->GetModelMetadata(&meta_ctx, selector, &metadata);
    if (!status.ok()) {
        prediction::Logger::Error(status.error_message());
        return 1;
    }

    api::PredictRequest request;
    request.set_request_id("demo-1");
    request.set_uid("u_1");
    *request.mutable_model() = selector;
    *request.mutable_feature_names() = metadata.feature_names();
    request.set_include_feature_log(true);
    auto* candidate = request.add_candidates();
    candidate->set_item_id("m_demo");
    // Synthetic smoke-test row, not a movie feature assembler.
    for (int i = 0; i < metadata.feature_names_size(); ++i) {
        candidate->add_features(0);
    }

    api::PredictResponse response;
    grpc::ClientContext ctx;
    ctx.set_deadline(std::chrono::system_clock::now() + std::chrono::seconds(2));
    status = stub->Predict(&ctx, request, &response);
    if (!status.ok()) {
        prediction::Logger::Error(status.error_message());
        return 1;
    }
    if (response.predictions_size() != 1 || response.feature_log_size() != 1 ||
        response.model_name() != metadata.name() ||
        response.model_version() != metadata.version() || metadata.output_names_size() != 1) {
        return 2;
    }
    const auto& output_name = metadata.output_names(0);
    const auto& scores = response.predictions(0).predictions();
    const auto score_entry = scores.find(output_name);
    const auto& raw_scores = response.feature_log(0).raw_predictions();
    const auto raw_entry = raw_scores.find(output_name);
    if (score_entry == scores.end() || raw_entry == raw_scores.end() ||
        raw_entry->second != score_entry->second) {
        return 2;
    }
    const double score = score_entry->second;
    if (!std::isfinite(score) || score < 0 || score > 1) {
        return 2;
    }
    prediction::Logger::Info("Prediction response:\n", response.DebugString());

    // Contract rejection: bad feature order, missing version, duplicate ID,
    // oversized batch.
    auto check = [&](const api::PredictRequest& req, grpc::StatusCode expected) {
        grpc::ClientContext c;
        c.set_deadline(std::chrono::system_clock::now() + std::chrono::seconds(2));
        api::PredictResponse r;
        return stub->Predict(&c, req, &r).error_code() == expected;
    };
    auto bad = request;
    bad.set_feature_names(0, "wrong");
    if (!check(bad, grpc::StatusCode::INVALID_ARGUMENT)) {
        return 3;
    }
    bad = request;
    bad.mutable_model()->set_version("absent");
    if (!check(bad, grpc::StatusCode::NOT_FOUND)) {
        return 3;
    }
    bad = request;
    *bad.add_candidates() = request.candidates(0);
    if (!check(bad, grpc::StatusCode::INVALID_ARGUMENT)) {
        return 3;
    }
    bad = request;
    for (int i = 0; i < 1024; ++i) {
        *bad.add_candidates() = request.candidates(0);
    }
    if (!check(bad, grpc::StatusCode::INVALID_ARGUMENT)) {
        return 3;
    }
    bad = request;
    bad.mutable_candidates(0)->mutable_features()->RemoveLast();
    if (!check(bad, grpc::StatusCode::INVALID_ARGUMENT)) {
        return 3;
    }
    bad = request;
    bad.mutable_candidates(0)->set_features(0, std::numeric_limits<float>::infinity());
    if (!check(bad, grpc::StatusCode::INVALID_ARGUMENT)) {
        return 3;
    }
    grpc::ClientContext expired;
    expired.set_deadline(std::chrono::system_clock::now() - std::chrono::seconds(1));
    api::PredictResponse ignored;
    if (stub->Predict(&expired, request, &ignored).error_code() !=
        grpc::StatusCode::DEADLINE_EXCEEDED) {
        return 3;
    }
    return 0;
}
