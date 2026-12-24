#pragma once

#include "ll/api/io/Logger.h"

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

namespace brpm {

class ModLogger {
public:
    static ModLogger& getInstance();

    void init(std::filesystem::path const& logFilePath, ll::io::Logger* llLogger);
    void shutdown();

    void info(std::string_view message);
    void warn(std::string_view message);
    void error(std::string_view message);

    [[nodiscard]] std::filesystem::path getLogPath() const { return mLogPath; }

private:
    void writeLine(std::string_view level, std::string_view message);

    std::mutex            mMutex;
    std::ofstream         mFile;
    std::filesystem::path mLogPath;
    ll::io::Logger*       mLlLogger = nullptr;
};

} // namespace brpm
