#include "mod/ModLogger.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace brpm {

namespace {

std::string currentTimestamp() {
    auto       now  = std::chrono::system_clock::now();
    std::time_t tt  = std::chrono::system_clock::to_time_t(now);
    std::tm    tm{};
#if defined(_WIN32)
    localtime_s(&tm, &tt);
#else
    localtime_r(&tt, &tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

} // namespace

ModLogger& ModLogger::getInstance() {
    static ModLogger instance;
    return instance;
}

void ModLogger::init(std::filesystem::path const& logFilePath, ll::io::Logger* llLogger) {
    std::lock_guard<std::mutex> lock(mMutex);
    mLlLogger = llLogger;
    mLogPath  = logFilePath;

    try {
        if (mLogPath.has_parent_path()) {
            std::filesystem::create_directories(mLogPath.parent_path());
        }
        if (mFile.is_open()) {
            mFile.close();
        }
        mFile.open(mLogPath, std::ios::out | std::ios::app);
        if (mFile.is_open()) {
            mFile << "\n===== BetterResourcePackManager Session [" << currentTimestamp() << "] =====\n";
            mFile.flush();
        }
    } catch (...) {
        if (mLlLogger) {
            mLlLogger->error("Failed to open mod log file at {}", mLogPath.string());
        }
    }
}

void ModLogger::shutdown() {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mFile.is_open()) {
        mFile << "[" << currentTimestamp() << "] [INFO] Mod logger shutting down.\n";
        mFile.flush();
        mFile.close();
    }
    mLlLogger = nullptr;
}

void ModLogger::info(std::string_view message) { writeLine("INFO", message); }
void ModLogger::warn(std::string_view message) { writeLine("WARN", message); }
void ModLogger::error(std::string_view message) { writeLine("ERROR", message); }

void ModLogger::writeLine(std::string_view level, std::string_view message) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mFile.is_open()) {
        mFile << "[" << currentTimestamp() << "] [" << level << "] " << message << "\n";
        mFile.flush();
    }
    if (mLlLogger) {
        if (level == "ERROR") {
            mLlLogger->error("{}", message);
        } else if (level == "WARN") {
            mLlLogger->warn("{}", message);
        } else {
            mLlLogger->info("{}", message);
        }
    }
}

} // namespace brpm
