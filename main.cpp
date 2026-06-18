#include <iostream>
#include <iomanip>
#include <thread>
#include <chrono>
#include <csignal>
#include <vector>
#include <memory>

#include "sensor.h"
#include "monitor.h"
#include "logger.h"
#include "database.h"

/**
 * Embedded IoT Monitor – Simulation
 * ==================================
 *
 * Zeigt, wie ein echtes Embedded-System (z.B. STM32, Raspberry Pi)
 * Sensoren ausliest, Grenzwerte überwacht und Daten loggt.
 * Der Event-Loop läuft hier als Hauptschleife – auf echter Hardware
 * wäre das die main()-Funktion mit Timer-Interrupts.
 *
 * Datenbank-Layer (SQLite) für strukturierte Speicherung und
 * CSV-Logger als Fallback – typisch für industrielle SCADA-Systeme.
 */

static volatile bool running = true;

// Signal-Handler (wie ein Reset-Button im Embedded-System)
void signalHandler(int) {
    std::cout << "\n[SYSTEM] Herunterfahren...\n";
    running = false;
}

// Hilfsfunktion: Zeile mit Trennern
void printSeparator() {
    std::cout << "──────────────────────────────────────────────────────\n";
}

// Alarm-Callback (wird vom Monitor aufgerufen – wie ein ISR)
void onAlarm(const Monitor::AlarmEvent& evt) {
    std::string levelStr = (evt.level == Monitor::AlarmLevel::Alarm) ? "🔴 ALARM" : "⚠️ WARNUNG";
    std::cout << "\n  ⚡ " << levelStr << " | "
              << evt.sensorName << " (" << evt.sensorType << "): "
              << std::fixed << std::setprecision(2) << evt.value << "\n";
}

int main() {
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    std::cout << "╔══════════════════════════════════════════════════════════╗\n";
    std::cout << "║      Embedded IoT Monitor v2.0                          ║\n";
    std::cout << "║      C++17 | SQLite | Event-Loop | SCADA-Alarm          ║\n";
    std::cout << "╚══════════════════════════════════════════════════════════╝\n\n";

    // ============================================================
    // 1. Sensoren initialisieren (wie Hardware-Treiber)
    // ============================================================
    std::vector<std::unique_ptr<Sensor>> sensors;
    sensors.push_back(std::make_unique<Sensor>(
        Sensor::Type::Temperature, "Kessel-Temp", 85.0, 0.5, 70.0, 110.0));
    sensors.push_back(std::make_unique<Sensor>(
        Sensor::Type::Pressure, "Leitungsdruck", 6.0, 0.2, 3.0, 10.0));
    sensors.push_back(std::make_unique<Sensor>(
        Sensor::Type::Vibration, "Motor-Vibration", 2.5, 0.3, 0.0, 8.0));

    // ============================================================
    // 2. Monitor mit Grenzwerten konfigurieren
    // ============================================================
    Monitor monitor;
    monitor.addSensor(*sensors[0], {82.0, 78.0, 95.0, 72.0});  // Kessel-Temp
    monitor.addSensor(*sensors[1], {7.0, 5.0, 9.0, 3.5});       // Leitungsdruck
    monitor.addSensor(*sensors[2], {4.0, 1.5, 6.5, 0.5});       // Motor-Vibration
    monitor.onAlarm(onAlarm);

    // ============================================================
    // 3. Datenbank (SQLite — Embedded-DB)
    // ============================================================
    try {
        Database db("sensor_data.db");

        // CSV-Logger als Fallback (klassisches Embedded-Logging)
        Logger logger("sensor_data.csv", 20);

        std::ofstream header("sensor_data.csv", std::ios::trunc);
        header << "Timestamp,Kessel-Temp (C),Leitungsdruck (bar),Motor-Vibration (mm/s)\n";
        header.close();

        // ============================================================
        // 4. Haupt-Event-Loop
        // ============================================================
        std::cout << "  Sensoren aktiv: " << sensors.size() << "\n";
        std::cout << "  Datenbank: sensor_data.db (SQLite)\n";
        std::cout << "  CSV-Fallback: sensor_data.csv\n";
        printSeparator();

        unsigned long cycle = 0;

        while (running) {
            cycle++;

            // 4a. Sensoren auslesen (wie I2C/SPI-Read)
            std::vector<double> readings;
            for (auto& s : sensors) {
                readings.push_back(s->read());
            }

            // 4b. In DB schreiben
            for (size_t i = 0; i < sensors.size(); ++i) {
                db.insertReading(sensors[i]->name(),
                                 sensors[i]->typeStr(),
                                 readings[i]);
            }

            // 4c. Grenzwerte prüfen + Alarme in DB
            monitor.checkAll(readings);
            for (const auto& alarm : monitor.recentAlarms()) {
                if (alarm.level == Monitor::AlarmLevel::Alarm) {
                    db.insertAlarm(alarm.sensorName, alarm.sensorType,
                                   alarm.value, "ALARM");
                } else if (alarm.level == Monitor::AlarmLevel::Warning) {
                    db.insertAlarm(alarm.sensorName, alarm.sensorType,
                                   alarm.value, "WARNING");
                }
            }
            monitor.clearRecentAlarms();

            // 4d. CSV-Fallback
            logger.log(readings);

            // 4e. DB-Flush (alle 20 Zyklen → reduziert Disk-Writes)
            if (cycle % 20 == 0) {
                db.flush();
            }

            // 4f. Konsolen-Update (alle 5 Zyklen)
            if (cycle % 5 == 0) {
                auto now = std::chrono::system_clock::now();
                auto tt  = std::chrono::system_clock::to_time_t(now);

                std::cout << "  [" << std::put_time(std::localtime(&tt), "%H:%M:%S") << "] "
                          << "Zyklus #" << cycle << "\n";

                for (size_t i = 0; i < sensors.size(); ++i) {
                    const char* unit = "";
                    switch (sensors[i]->type()) {
                        case Sensor::Type::Temperature: unit = "°C"; break;
                        case Sensor::Type::Pressure:    unit = " bar"; break;
                        case Sensor::Type::Vibration:   unit = " mm/s"; break;
                    }
                    std::cout << "    " << sensors[i]->name() << ": "
                              << std::fixed << std::setprecision(2)
                              << std::setw(7) << readings[i] << unit;

                    // Alarm-Indikator
                    if (readings[i] >= 95.0 || readings[i] <= 72.0 ||
                        readings[i] >= 9.0  || readings[i] <= 3.5  ||
                        readings[i] >= 6.5  || readings[i] <= 0.5) {
                        std::cout << " 🔴";
                    } else if (readings[i] >= 82.0 || readings[i] <= 78.0 ||
                               readings[i] >= 7.0  || readings[i] <= 5.0  ||
                               readings[i] >= 4.0  || readings[i] <= 1.5) {
                        std::cout << " ⚠️";
                    }
                    std::cout << "\n";
                }

                // DB-Statistiken
                std::cout << "    📊 DB: "
                          << db.totalReadings() << " Messungen, "
                          << db.totalAlarms() << " Alarme, "
                          << db.fileSize() / 1024 << " KB\n";
                printSeparator();
            }

            // Embedded-typisch: 500ms Pause
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }

        // ============================================================
        // 5. Cleanup + DB-Report
        // ============================================================
        db.flush();

        std::cout << "\n[SYSTEM] === Abschlussbericht ===\n";

        // Sensor-Statistiken aus der DB
        for (const auto& s : sensors) {
            auto avg = db.avgReading(s->name(), 100);
            auto min = db.minReading(s->name(), 100);
            auto max = db.maxReading(s->name(), 100);
            std::cout << "  📈 " << s->name() << ": "
                      << "Min=" << std::fixed << std::setprecision(2) << min
                      << "  Ø=" << avg
                      << "  Max=" << max << "\n";
        }

        // Letzte Alarme
        auto lastAlarms = db.lastAlarms(5);
        if (!lastAlarms.empty()) {
            std::cout << "\n  🚨 Letzte Alarme:\n";
            for (const auto& a : lastAlarms) {
                auto tt = std::chrono::system_clock::to_time_t(a.timestamp);
                std::cout << "    [" << std::put_time(std::localtime(&tt), "%H:%M:%S") << "] "
                          << a.level << " | " << a.sensorName << ": "
                          << a.value << "\n";
            }
        }

        std::cout << "\n  💾 DB-Größe: " << db.fileSize() / 1024 << " KB\n";
        logger.printStats();
        std::cout << "[SYSTEM] Datenbank: sensor_data.db\n";
        std::cout << "[SYSTEM] Programm beendet.\n\n";

    } catch (const std::exception& e) {
        std::cerr << "[FATAL] " << e.what() << "\n";
        return 1;
    }

    return 0;
}
