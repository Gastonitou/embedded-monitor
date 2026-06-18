#ifndef SENSOR_H
#define SENSOR_H

#include <string>
#include <functional>
#include <random>

/**
 * Simulierter Embedded-Sensor.
 * Erzeugt realistische Messwerte mit Rauschen und gelegentlichen Ausreißern.
 * Im Embedded-Kontext würde hier der I/O-Treiber (I2C/SPI/ADC) stehen.
 */
class Sensor {
public:
    enum class Type { Temperature, Pressure, Vibration };

    Sensor(Type type, const std::string& name, double nominal, double noise, double min, double max);

    double read();                 // Einzelmessung
    Type    type() const;
    std::string typeStr() const;
    std::string name() const;
    double   min() const;
    double   max() const;

private:
    Type   type_;
    std::string  name_;
    double nominal_;
    double noise_;
    double min_;
    double max_;

    // Zufallsengine (pro Sensor, thread-safe in Single-Thread-Embedded)
    std::mt19937 rng_;
    std::normal_distribution<double> dist_;
    double lastValue_;
};

#endif // SENSOR_H
