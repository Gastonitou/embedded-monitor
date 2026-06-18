#include "sensor.h"
#include <chrono>
#include <iomanip>
#include <sstream>

Sensor::Sensor(Type type, const std::string& name, double nominal, double noise, double min, double max)
    : type_(type), name_(name), nominal_(nominal), noise_(noise), min_(min), max_(max)
    , rng_(std::random_device{}())
    , dist_(0.0, noise_)
    , lastValue_(nominal_)
{}

double Sensor::read() {
    // Embedded-Verhalten: Wert driftet leicht, gelegentlich ein Ausreißer
    double drift = (std::rand() % 100 < 5) ? ((std::rand() % 20) - 10) * noise_ : 0.0;
    double sample = nominal_ + dist_(rng_) + drift * 0.5;

    // Einschwingen auf vorherigen Wert (Sensor-Trägheit simulieren)
    lastValue_ = 0.7 * lastValue_ + 0.3 * sample;

    // Clamping auf [min, max]
    if (lastValue_ < min_) lastValue_ = min_;
    if (lastValue_ > max_) lastValue_ = max_;

    return lastValue_;
}

Sensor::Type Sensor::type() const { return type_; }

std::string Sensor::typeStr() const {
    switch (type_) {
        case Type::Temperature: return "Temperatur";
        case Type::Pressure:    return "Druck";
        case Type::Vibration:   return "Vibration";
    }
    return "Unknown";
}

std::string Sensor::name() const { return name_; }
double Sensor::min() const { return min_; }
double Sensor::max() const { return max_; }
