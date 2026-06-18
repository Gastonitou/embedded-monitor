#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <fstream>
#include <vector>
#include <chrono>

/**
 * Zyklischer Ringpuffer + Datei-Logging.
 * Embedded-typisch: schreibt in RAM-Puffer und spült periodisch auf SD/Flash.
 */
class Logger {
public:
    struct DataPoint {
        std::chrono::system_clock::time_point timestamp;
        std::vector<double> sensorValues;
    };

    Logger(const std::string& filename, size_t bufferSize = 64);
    ~Logger();

    void log(const std::vector<double>& readings);
    void flush();   // Puffer auf Disk schreiben (wie SD-Karte in Embedded)
    void printStats() const;
    size_t totalLogged() const;

private:
    std::string  filename_;
    std::ofstream file_;
    std::vector<DataPoint> buffer_;
    size_t       bufferSize_;
    size_t       totalLogged_;
};

#endif // LOGGER_H
