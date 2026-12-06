#pragma once
#include <memory>
#include <string>
#include <vector>

namespace prediction {
// Request-local row-major dense FP32 input. No backend-specific types cross
// this API.
struct Batch {
    std::size_t rows = 0, columns = 0;
    std::vector<float> values;
};

struct Output {
    std::vector<std::string> names;
    std::vector<double> values;
};

class InferenceBackend {
   public:
    virtual ~InferenceBackend() = default;
    virtual const std::vector<std::string>& feature_names() const = 0;
    // Implementations must permit concurrent const calls; output is row-major.
    virtual Output Predict(const Batch& batch) const = 0;
};
inline constexpr char kDefaultGbdtOutputName[] = "high_rating_probability";
std::shared_ptr<const InferenceBackend> LoadGbdt(
    const std::string& path, const std::string& output_name = kDefaultGbdtOutputName);
// Future ONNX backend implements this contract for dense inputs; sequence/ID
// tensors will require a versioned typed-input extension, rather than encoding
// IDs as float.
}  // namespace prediction
