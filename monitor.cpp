#include "monitor.h"
#include <iostream>

Monitor::Monitor() {}

void Monitor::addSensor(const Sensor& sensor, Threshold thresh) {
    sensors_.push_back({sensor, thresh});
}

void Monitor::checkAll(const std::vector<double>& readings) {
    if (readings.size() != sensors_.size()) return;

    for (size_t i = 0; i < sensors_.size(); ++i) {
        const auto& s   = sensors_[i];
        double val      = readings[i];
        AlarmLevel level = AlarmLevel::None;

        if (val >= s.threshold.alarmHigh || val <= s.threshold.alarmLow) {
            level = AlarmLevel::Alarm;
        } else if (val >= s.threshold.warnHigh || val <= s.threshold.warnLow) {
            level = AlarmLevel::Warning;
        }

        if (level != AlarmLevel::None) {
            AlarmEvent evt{
                s.sensor.name(),
                s.sensor.typeStr(),
                val,
                level,
                std::chrono::system_clock::now()
            };
            recentAlarms_.push_back(evt);
            if (alarmCallback_) {
                alarmCallback_(evt);
            }

            // Begrenze recent-Alarm-Liste
            if (recentAlarms_.size() > 100) {
                recentAlarms_.erase(recentAlarms_.begin());
            }
        }
    }
}

void Monitor::onAlarm(AlarmCallback cb) {
    alarmCallback_ = std::move(cb);
}

const std::vector<Monitor::AlarmEvent>& Monitor::recentAlarms() const {
    return recentAlarms_;
}

void Monitor::clearRecentAlarms() {
    recentAlarms_.clear();
}
