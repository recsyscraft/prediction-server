#include "prediction/backend.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "prediction/logger.h"
void Require(bool condition) {
    if (!condition) {
        throw std::runtime_error("test assertion failed");
    }
}

template <class F>
void Reject(F fn) {
    bool rejected = false;
    try {
        fn();
    } catch (const std::exception&) {
        rejected = true;
    }
    Require(rejected);
}

int main(int argc, char** argv) {
    try {
        if (argc != 2) {
            return 2;
        }
        auto backend = prediction::LoadGbdt(argv[1]);
        Require(backend->feature_names().size() == 32);
        prediction::Batch batch{3, 32, std::vector<float>(96, 0)};
        batch.values[32 + 29] = .3f;
        batch.values[64 + 29] = .6f;
        auto out = backend->Predict(batch);
        // Independently determined leaves in the checked-in LightGBM fixture: 0,
        // 1, 3.
        std::vector<double> margins{.31601881952917477, .62803180588702523, .75283700043016544};
        for (int i = 0; i < 3; ++i) {
            Require(std::abs(out.values[i] - 1 / (1 + std::exp(-margins[i]))) < 1e-12);
        }
        Require(out.names == std::vector<std::string>{"high_rating_probability"});
        Reject([&] {
            auto bad = batch;
            bad.columns = 31;
            backend->Predict(bad);
        });
        Reject([&] {
            auto bad = batch;
            bad.values.pop_back();
            backend->Predict(bad);
        });
        Reject([&] {
            auto bad = batch;
            bad.values[0] = std::numeric_limits<float>::infinity();
            backend->Predict(bad);
        });
        Reject([&] { prediction::LoadGbdt("/nonexistent-model"); });
        std::atomic<bool> consistent{true};
        std::vector<std::thread> workers;
        for (int i = 0; i < 8; ++i) {
            workers.emplace_back([&] {
                for (int j = 0; j < 100; ++j) {
                    if (backend->Predict(batch).values != out.values) {
                        consistent = false;
                    }
                }
            });
        }
        for (auto& thread : workers) {
            thread.join();
        }
        Require(consistent);
        // Temporary models exercise missing values, unsupported categorical splits
        // and cycles.
        auto temp =
            std::filesystem::temp_directory_path() /
            ("prediction-test-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".txt");
        struct Cleanup {
            std::filesystem::path p;
            ~Cleanup() { std::filesystem::remove(p); }
        } cleanup{temp};
        auto model = [&](int decision, const std::string& children) {
            std::ofstream f(temp);
            f << "tree\nversion=v4\nnum_class=1\nnum_tree_per_iteration=1\nmax_"
                 "feature_idx=0\nobjective=binary "
                 "sigmoid:1\nfeature_names=x\nTree=0\nnum_leaves=2\nnum_cat=0\nsplit_"
                 "feature=0\nthreshold=0.5\ndecision_type="
              << decision << "\nleft_child=" << children
              << "\nright_child=-2\nleaf_value=-1 1\nis_linear=0\nend of trees\n";
        };
        model(10, "-1");
        auto tiny = prediction::LoadGbdt(temp.string());
        auto nan = std::numeric_limits<float>::quiet_NaN();
        auto values = tiny->Predict({3, 1, {nan, .5f, .6f}}).values;
        Require(values[0] == values[1] && values[2] > values[1]);
        model(8, "-1");
        tiny = prediction::LoadGbdt(temp.string());
        Require(tiny->Predict({1, 1, {nan}}).values[0] > .5);
        model(6, "-1");
        tiny = prediction::LoadGbdt(temp.string());
        Require(tiny->Predict({1, 1, {0}}).values[0] < .5);
        model(1, "-1");
        Reject([&] { prediction::LoadGbdt(temp.string()); });
        model(2, "0");
        Reject([&] { prediction::LoadGbdt(temp.string()); });
        prediction::Logger::Info("backend tests passed");
    } catch (const std::exception& e) {
        prediction::Logger::Error(e.what());
        return 1;
    }
}
