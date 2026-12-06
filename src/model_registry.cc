#include "model_registry.h"

#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace prediction {

ModelRegistry::ModelRegistry(const std::filesystem::path& manifest) {
    std::ifstream input(manifest);
    nlohmann::json config;
    if (!input) {
        throw std::runtime_error("cannot open manifest");
    }

    input >> config;
    for (const auto& entry : config.at("models")) {
        Model m{entry.at("name"), entry.at("version"), entry.at("backend"), nullptr, {}};

        if (m.name.empty() || m.version.empty()) {
            throw std::runtime_error("empty model identity");
        }

        if (m.backend != "gbdt") {
            throw std::runtime_error("backend not implemented: " + m.backend);
        }

        const auto base = manifest.parent_path();
        m.engine = prediction::LoadGbdt(
            (base / entry.at("artifact").get<std::string>()).string(),
            entry.value("output_name", std::string(kDefaultGbdtOutputName)));
        std::ifstream schema_file(base / entry.at("schema").get<std::string>());
        nlohmann::json schema;
        schema_file >> schema;

        if (schema.at("feature_names").get<std::vector<std::string>>() !=
                m.engine->feature_names() ||
            schema.at("num_features").get<std::size_t>() != m.engine->feature_names().size()) {
            throw std::runtime_error("artifact/schema mismatch");
        }

        // Warm up before publication and before opening the listening socket.
        auto cols = m.engine->feature_names().size();
        auto output = m.engine->Predict({1, cols, std::vector<float>(cols, 0)});
        if (output.names.size() != 1 ||
            output.values.size() != 1 || !std::isfinite(output.values[0])) {
            throw std::runtime_error("warmup failed");
        }

        m.output_names = std::move(output.names);

        if (!models_.emplace(std::make_pair(m.name, m.version), m).second) {
            throw std::runtime_error("duplicate model version");
        }

        if (entry.value("default", false) && !defaults_.emplace(m.name, m.version).second) {
            throw std::runtime_error("duplicate default version");
        }
    }

    if (models_.empty()) {
        throw std::runtime_error("empty registry");
    }

    for (const auto& pair : models_) {
        if (!defaults_.count(pair.second.name)) {
            throw std::runtime_error("model has no default");
        }
    }
}

const Model* ModelRegistry::Find(const std::string& name,
                                 const std::string& requested_version) const {
    auto version = requested_version;
    if (version.empty()) {
        auto it = defaults_.find(name);
        if (it == defaults_.end()) {
            return nullptr;
        }
        version = it->second;
    }

    auto it = models_.find({name, version});
    return it == models_.end() ? nullptr : &it->second;
}

}  // namespace prediction
