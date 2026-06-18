#ifndef MONITOR_H
#define MONITOR_H

#include "sensor.h"
#include <vector>
#include <functional>
#include <chrono>

/**
 * Grenzwert-Überwachung mit Alarm-Logik.
 * Wie ein embedded watchdog / SCADA-Alarm-Manager.
 */
class Monitor {
public:
    struct Threshold {
        double warnHigh;
        double warnLow;
        double alarmHigh;
        double alarmLow;
    };

    enum class AlarmLevel { None, Warning, Alarm };

    struct AlarmEvent {
        std::string sensorName;
        std::string sensorType;
        double      value;
        AlarmLevel  level;
        std::chrono::system_clock::time_point timestamp;
    };

    Monitor();

    void addSensor(const Sensor& sensor, Threshold thresh);
    void checkAll(const std::vector<double>& readings);

    // Rückruffunktion für Alarm-Ereignisse (ähnlich ISR-Callback in Embedded)
    using AlarmCallback = std::function<void(const AlarmEvent&)>;
    void onAlarm(AlarmCallback cb);

    const std::vector<AlarmEvent>& recentAlarms() const;
    void clearRecentAlarms();

private:
    struct MonitoredSensor {
        Sensor    sensor;
        Threshold threshold;
    };

    std::vector<MonitoredSensor> sensors_;
    std::vector<AlarmEvent> recentAlarms_;
    AlarmCallback alarmCallback_;
};

#endif // MONITOR_H
