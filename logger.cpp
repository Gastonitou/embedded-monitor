#include "logger.h"
#include <iostream>
#include <iomanip>
#include <sstream>

Logger::Logger(const std::string& filename, size_t bufferSize)
    : filename_(filename), bufferSize_(bufferSize), totalLogged_(0)
{
    file_.open(filename_, std::ios::app);
    if (!file_.is_open()) {
        std::cerr << "[LOGGER] FEHLER: Konnte " << filename_ << " nicht öffnen!\n";
    }
}

Logger::~Logger() {
    flush();
    if (file_.is_open()) file_.close();
}

void Logger::log(const std::vector<double>& readings) {
    DataPoint dp{std::chrono::system_clock::now(), readings};
    buffer_.push_back(dp);
    totalLogged_++;

    if (buffer_.size() >= bufferSize_) {
        flush();
    }
}

void Logger::flush() {
    if (!file_.is_open() || buffer_.empty()) return;

    for (const auto& dp : buffer_) {
        auto tt = std::chrono::system_clock::to_time_t(dp.timestamp);
        std::tm tm = *std::localtime(&tt);
        file_ << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");

        for (double val : dp.sensorValues) {
            file_ << "," << std::fixed << std::setprecision(2) << val;
        }
        file_ << "\n";
    }
    file_.flush();
    buffer_.clear();
}

void Logger::printStats() const {
    std::cout << "[LOGGER] Gesamt geloggt: " << totalLogged_ << " Messungen\n";
    std::cout << "[LOGGER] Aktuell im Puffer: " << buffer_.size() << "\n";
    std::cout << "[LOGGER] Datei: " << filename_ << "\n";
}

size_t Logger::totalLogged() const { return totalLogged_; }
