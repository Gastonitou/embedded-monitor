#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>
#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <stdexcept>

/**
 * Embedded SQLite3-Datenbank für industrielle Sensor-Datenerfassung.
 *
 * - RAII: Verbindung wird im Konstruktor geöffnet, im Destruktor geschlossen.
 * - Prepared Statements: Wiederverwendbar, sicher vor SQL-Injection.
 * - Zeilenweises Batch-Insert (Ringpuffer → DB-Flush).
 *
 * Typisch für Embedded-Systeme: SQLite braucht keinen Server,
 * ist single-file und extrem ressourcenschonend.
 */

// Ein Datensatz aus der Sensor-Tabelle
struct SensorRecord {
    std::chrono::system_clock::time_point timestamp;
    std::string sensorName;
    std::string sensorType;
    double      value;
};

// Ein Alarm-Datensatz
struct AlarmRecord {
    std::chrono::system_clock::time_point timestamp;
    std::string sensorName;
    std::string sensorType;
    double      value;
    std::string level;   // "WARNING" oder "ALARM"
};

class Database {
public:
    // RAII: Öffnet DB beim Erstellen
    explicit Database(const std::string& dbPath);
    ~Database();

    // Keine Kopien (SQLite-Verbindung ist nicht kopierbar)
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // === Schreib-Operationen ===

    // Sensor-Messwert speichern
    void insertReading(const std::string& sensorName,
                       const std::string& sensorType,
                       double value);

    // Alarm-Ereignis speichern
    void insertAlarm(const std::string& sensorName,
                     const std::string& sensorType,
                     double value,
                     const std::string& level);

    // Puffer leeren (bei Embedded: SD/Flash-Schreibzyklus)
    void flush();

    // === Lese-Operationen (für Reports / Dashboard) ===

    // Letzte N Messungen eines Sensors
    std::vector<SensorRecord> lastReadings(const std::string& sensorName, int limit = 50);

    // Letzte N Alarme
    std::vector<AlarmRecord> lastAlarms(int limit = 20);

    // Aggregation: Durchschnitt der letzten N Messungen
    double avgReading(const std::string& sensorName, int lastN = 100);

    // Aggregation: Min/Max
    double minReading(const std::string& sensorName, int lastN = 100);
    double maxReading(const std::string& sensorName, int lastN = 100);

    // Anzahl Messungen gesamt
    int totalReadings();
    int totalAlarms();

    // DB-Größe auf Disk
    size_t fileSize();

private:
    sqlite3* db_{nullptr};

    // Prepared Statements (wiederverwendbar, kein SQL-Parsing pro Insert)
    sqlite3_stmt* stmtInsertReading_{nullptr};
    sqlite3_stmt* stmtInsertAlarm_{nullptr};
    sqlite3_stmt* stmtLastReadings_{nullptr};
    sqlite3_stmt* stmtLastAlarms_{nullptr};
    sqlite3_stmt* stmtAvgReading_{nullptr};
    sqlite3_stmt* stmtMinReading_{nullptr};
    sqlite3_stmt* stmtMaxReading_{nullptr};

    // Batch-Counter für periodisches Flushen
    int unflushed_{0};

    void prepareStatements();
    void finalizeStatements();
    void execOrThrow(const std::string& sql);
};

#endif // DATABASE_H
