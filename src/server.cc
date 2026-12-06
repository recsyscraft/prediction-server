#include <grpcpp/grpcpp.h>
#include <grpcpp/health_check_service_interface.h>

#include <stdexcept>
#include <string>

#include "model_registry.h"
#include "prediction/logger.h"
#include "prediction_rpc_service.h"

int main(int argc, char** argv) {
    if (argc > 3) {
        prediction::Logger::Error("usage: prediction_server [manifest] [listen_address]");
        return 2;
    }

    try {
        prediction::ModelRegistry registry(argc > 1 ? argv[1] : "config/models.json");
        prediction::PredictionRpcService service(registry);

        grpc::EnableDefaultHealthCheckService(true);
        grpc::ServerBuilder builder;

        int port = 0;

        std::string address = argc > 2 ? argv[2] : "127.0.0.1:50051";

        builder.AddListeningPort(address, grpc::InsecureServerCredentials(), &port);
        builder.SetMaxReceiveMessageSize(4 * 1024 * 1024);
        builder.SetMaxSendMessageSize(4 * 1024 * 1024);
        builder.SetSyncServerOption(grpc::ServerBuilder::SyncServerOption::NUM_CQS, 2);
        builder.SetSyncServerOption(grpc::ServerBuilder::SyncServerOption::MIN_POLLERS, 2);
        builder.SetSyncServerOption(grpc::ServerBuilder::SyncServerOption::MAX_POLLERS, 16);
        builder.RegisterService(&service);

        auto server = builder.BuildAndStart();
        if (!server || !port) {
            throw std::runtime_error("cannot bind listening address");
        }

        prediction::Logger::Info("prediction_server listening on ", address);
        server->Wait();
    } catch (const std::exception& e) {
        prediction::Logger::Error("startup failed: ", e.what());
        return 1;
    }
}
