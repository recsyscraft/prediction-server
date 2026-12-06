#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "prediction/backend.h"
#include "prediction/logger.h"

int main(int argc, char** argv) {
    if (argc != 3) {
        return 2;
    }
    try {
        auto backend = prediction::LoadGbdt(argv[1]);
        prediction::Batch batch{0, backend->feature_names().size(), {}};
        std::ifstream file(argv[2]);
        if (!file) {
            return 2;
        }
        std::string line;
        while (std::getline(file, line)) {
            std::istringstream row(line);
            std::string value;
            std::size_t cols = 0;
            while (row >> value) {
                batch.values.push_back(std::stof(value));
                ++cols;
            }
            if (cols != batch.columns) {
                return 2;
            }
            ++batch.rows;
        }
        for (double v : backend->Predict(batch).values) {
            std::cout << std::setprecision(17) << v << '\n';
        }
    } catch (const std::exception& e) {
        prediction::Logger::Error(e.what());
        return 1;
    }
}
