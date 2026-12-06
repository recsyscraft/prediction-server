#pragma once

#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace prediction::gbdt {

using Fields = std::map<std::string, std::string>;
template <class T>
std::vector<T> List(const std::string& text) {
    std::istringstream in(text);
    std::vector<T> result;
    T value;
    while (in >> value) {
        result.push_back(value);
    }
    if (!in.eof()) {
        throw std::runtime_error("invalid model array");
    }
    return result;
}

inline const std::string& Required(const Fields& fields, const std::string& key) {
    auto it = fields.find(key);
    if (it == fields.end()) {
        throw std::runtime_error("missing model field: " + key);
    }
    return it->second;
}

inline int Integer(const std::string& s) {
    auto v = List<int>(s);
    if (v.size() != 1) {
        throw std::runtime_error("invalid model integer");
    }
    return v[0];
}

}  // namespace prediction::gbdt
