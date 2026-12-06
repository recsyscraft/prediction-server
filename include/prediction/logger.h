#pragma once

#include <iostream>
#include <mutex>
#include <sstream>

namespace prediction {

class Logger {
   public:
    template <typename... Args>
    static void Info(const Args&... args) {
        Write("INFO", args...);
    }

    template <typename... Args>
    static void Error(const Args&... args) {
        Write("ERROR", args...);
    }

   private:
    template <typename... Args>
    static void Write(const char* level, const Args&... args) {
        std::ostringstream message;
        (message << ... << args);
        const std::lock_guard<std::mutex> lock(mutex_);
        std::clog << '[' << level << "] " << message.str() << std::endl;
    }

    inline static std::mutex mutex_;
};

}  // namespace prediction
