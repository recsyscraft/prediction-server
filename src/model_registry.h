#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include "prediction/backend.h"

namespace prediction {

struct Model {
    std::string name, version, backend;
    std::shared_ptr<const InferenceBackend> engine;
    std::vector<std::string> output_names;
};

class ModelRegistry {
   public:
    explicit ModelRegistry(const std::filesystem::path& manifest);
    const Model* Find(const std::string& name, const std::string& requested_version) const;

   private:
    std::map<std::pair<std::string, std::string>, Model> models_;
    std::map<std::string, std::string> defaults_;
};

}  // namespace prediction
