#include <cmath>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>

#include "gbdt_tree.h"
#include "prediction/backend.h"

namespace prediction {
namespace {
using gbdt::Fields;
using gbdt::Integer;
using gbdt::List;
using gbdt::Required;
using gbdt::Tree;

class GbdtBackend final : public InferenceBackend {
   public:
    GbdtBackend(const std::string& path, const std::string& output_name)
        : output_name_(output_name) {
        if (output_name_.find_first_not_of(" \t\r\n") == std::string::npos) {
            throw std::invalid_argument("empty GBDT output name");
        }
        std::ifstream input(path);
        if (!input) {
            throw std::runtime_error("cannot open model: " + path);
        }
        Fields header, current;
        std::vector<Fields> trees;
        bool in_tree = false;
        std::string line;
        if (!std::getline(input, line) || line != "tree") {
            throw std::runtime_error("not a LightGBM model");
        }
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line == "end of trees") {
                if (in_tree) {
                    trees.push_back(current);
                }
                in_tree = false;
                break;
            }
            if (line == "average_output") {
                throw std::runtime_error("averaged ensembles unsupported");
            }
            auto eq = line.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            auto key = line.substr(0, eq), value = line.substr(eq + 1);
            if (key == "Tree") {
                if (Integer(value) != static_cast<int>(trees.size()) + (in_tree ? 1 : 0)) {
                    throw std::runtime_error("invalid tree sequence");
                }
                if (in_tree) {
                    trees.push_back(current);
                }
                current.clear();
                in_tree = true;
            } else {
                auto& fields = in_tree ? current : header;
                if (!fields.emplace(key, value).second) {
                    throw std::runtime_error("duplicate model field");
                }
            }
        }

        if (line != "end of trees") {
            throw std::runtime_error("truncated model");
        }
        if (Required(header, "version") != "v4" || Integer(Required(header, "num_class")) != 1 ||
            Integer(Required(header, "num_tree_per_iteration")) != 1 ||
            header.count("average_output")) {
            throw std::runtime_error("unsupported model format");
        }

        auto objective = List<std::string>(Required(header, "objective"));
        if (objective.size() != 2 || objective[0] != "binary" ||
            objective[1].rfind("sigmoid:", 0) != 0) {
            throw std::runtime_error("only binary sigmoid objective supported");
        }
        auto sig = List<double>(objective[1].substr(8));
        if (sig.size() != 1 || !std::isfinite(sig[0]) || sig[0] <= 0) {
            throw std::runtime_error("invalid sigmoid");
        }
        sigmoid_ = sig[0];

        names_ = List<std::string>(Required(header, "feature_names"));
        if (names_.empty() ||
            std::set<std::string>(names_.begin(), names_.end()).size() != names_.size() ||
            Integer(Required(header, "max_feature_idx")) != static_cast<int>(names_.size()) - 1 ||
            trees.empty()) {
            throw std::runtime_error("invalid feature schema or empty ensemble");
        }
        for (const auto& f : trees) {
            trees_.emplace_back(f, names_.size());
        }
    }

    const std::vector<std::string>& feature_names() const override { return names_; }
    Output Predict(const Batch& batch) const override {
        if (batch.columns != names_.size() ||
            batch.rows > std::numeric_limits<std::size_t>::max() / batch.columns ||
            batch.values.size() != batch.rows * batch.columns) {
            throw std::invalid_argument("invalid batch shape");
        }
        for (float v : batch.values) {
            if (std::isinf(v)) {
                throw std::invalid_argument("infinite feature");
            }
        }

        Output out{{output_name_}, {}};
        out.values.reserve(batch.rows);
        for (std::size_t r = 0; r < batch.rows; ++r) {
            double margin = 0;
            for (const auto& tree : trees_) {
                margin += tree.Eval(batch.values.data() + r * batch.columns);
            }
            // leaf_value already includes learning rate and the initial score.
            double z = sigmoid_ * margin;
            out.values.push_back(z >= 0 ? 1 / (1 + std::exp(-z)) : std::exp(z) / (1 + std::exp(z)));
        }
        return out;
    }

   private:
    const std::string output_name_;
    double sigmoid_ = 1;
    std::vector<std::string> names_;
    std::vector<Tree> trees_;
};
}  // namespace
std::shared_ptr<const InferenceBackend> LoadGbdt(const std::string& path,
                                                const std::string& output_name) {
    return std::make_shared<GbdtBackend>(path, output_name);
}
}  // namespace prediction
