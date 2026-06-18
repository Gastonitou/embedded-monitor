#include "database.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <sys/stat.h>

// ============================================================
// RAII: Konstruktor / Destruktor
// ============================================================

Database::Database(const std::string& dbPath) {
    int rc = sqlite3_open(dbPath.c_str(), &db_);
    if (rc != SQLITE_OK) {
        std::string err = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error("SQLite: " + err);
    }

    // WAL-Modus: besser für Embedded mit vielen kleinen Writes
    execOrThrow("PRAGMA journal_mode=WAL");
    execOrThrow("PRAGMA synchronous=NORMAL");
    execOrThrow("PRAGMA foreign_keys=ON");

    // Tabellen anlegen (CREATE TABLE IF NOT EXISTS)
    execOrThrow(
        "CREATE TABLE IF NOT EXISTS sensor_readings ("
        "  id        INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  timestamp TEXT    NOT NULL DEFAULT (datetime('now')),"
        "  sensor    TEXT    NOT NULL,"
        "  type      TEXT    NOT NULL,"
        "  value     REAL    NOT NULL"
        ")"
    );

    execOrThrow(
        "CREATE TABLE IF NOT EXISTS alarm_events ("
        "  id        INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  timestamp TEXT    NOT NULL DEFAULT (datetime('now')),"
        "  sensor    TEXT    NOT NULL,"
        "  type      TEXT    NOT NULL,"
        "  value     REAL    NOT NULL,"
        "  level     TEXT    NOT NULL"
        ")"
    );

    // Index für schnelle Abfragen nach Sensor + Zeit
    execOrThrow(
        "CREATE INDEX IF NOT EXISTS idx_readings_sensor "
        "ON sensor_readings(sensor, timestamp)"
    );
    execOrThrow(
        "CREATE INDEX IF NOT EXISTS idx_alarms_time "
        "ON alarm_events(timestamp)"
    );

    prepareStatements();
}

Database::~Database() {
    finalizeStatements();
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

// ============================================================
// Prepared Statements initialisieren
// ============================================================

void Database::prepareStatements() {
    auto prep = [&](const char* sql, sqlite3_stmt** stmt) {
        int rc = sqlite3_prepare_v2(db_, sql, -1, stmt, nullptr);
        if (rc != SQLITE_OK) {
            throw std::runtime_error(
                "SQLite prepare failed: " + std::string(sqlite3_errmsg(db_))
            );
        }
    };

    // ---- INSERT ----
    prep(
        "INSERT INTO sensor_readings (sensor, type, value) VALUES (?, ?, ?)",
        &stmtInsertReading_
    );
    prep(
        "INSERT INTO alarm_events (sensor, type, value, level) VALUES (?, ?, ?, ?)",
        &stmtInsertAlarm_
    );

    // ---- SELECT ----
    prep(
        "SELECT timestamp, sensor, type, value FROM sensor_readings "
        "WHERE sensor = ? ORDER BY id DESC LIMIT ?",
        &stmtLastReadings_
    );
    prep(
        "SELECT timestamp, sensor, type, value, level FROM alarm_events "
        "ORDER BY id DESC LIMIT ?",
        &stmtLastAlarms_
    );

    // ---- Aggregation ----
    prep(
        "SELECT AVG(value) FROM ("
        "  SELECT value FROM sensor_readings WHERE sensor = ? ORDER BY id DESC LIMIT ?"
        ")",
        &stmtAvgReading_
    );
    prep(
        "SELECT MIN(value) FROM ("
        "  SELECT value FROM sensor_readings WHERE sensor = ? ORDER BY id DESC LIMIT ?"
        ")",
        &stmtMinReading_
    );
    prep(
        "SELECT MAX(value) FROM ("
        "  SELECT value FROM sensor_readings WHERE sensor = ? ORDER BY id DESC LIMIT ?"
        ")",
        &stmtMaxReading_
    );
}

void Database::finalizeStatements() {
    auto fin = [](sqlite3_stmt* stmt) {
        if (stmt) sqlite3_finalize(stmt);
    };
    fin(stmtInsertReading_);
    fin(stmtInsertAlarm_);
    fin(stmtLastReadings_);
    fin(stmtLastAlarms_);
    fin(stmtAvgReading_);
    fin(stmtMinReading_);
    fin(stmtMaxReading_);
}

// ============================================================
// Hilfsfunktionen
// ============================================================

void Database::execOrThrow(const std::string& sql) {
    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::string err = errMsg ? errMsg : "unknown error";
        sqlite3_free(errMsg);
        throw std::runtime_error("SQLite exec: " + err);
    }
}

// ============================================================
// INSERT
// ============================================================

void Database::insertReading(const std::string& sensorName,
                              const std::string& sensorType,
                              double value) {
    sqlite3_reset(stmtInsertReading_);
    sqlite3_bind_text(stmtInsertReading_, 1, sensorName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmtInsertReading_, 2, sensorType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmtInsertReading_, 3, value);

    int rc = sqlite3_step(stmtInsertReading_);
    if (rc != SQLITE_DONE) {
        std::cerr << "[DB] Insert-Fehler: " << sqlite3_errmsg(db_) << "\n";
    }
    unflushed_++;
}

void Database::insertAlarm(const std::string& sensorName,
                            const std::string& sensorType,
                            double value,
                            const std::string& level) {
    sqlite3_reset(stmtInsertAlarm_);
    sqlite3_bind_text(stmtInsertAlarm_, 1, sensorName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmtInsertAlarm_, 2, sensorType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmtInsertAlarm_, 3, value);
    sqlite3_bind_text(stmtInsertAlarm_, 4, level.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmtInsertAlarm_);
    if (rc != SQLITE_DONE) {
        std::cerr << "[DB] Insert-Alarm-Fehler: " << sqlite3_errmsg(db_) << "\n";
    }
    unflushed_++;
}

void Database::flush() {
    if (unflushed_ > 0 && db_) {
        sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr);
        sqlite3_exec(db_, "BEGIN TRANSACTION", nullptr, nullptr, nullptr);
        unflushed_ = 0;
    }
}

// ============================================================
// SELECT
// ============================================================

std::vector<SensorRecord> Database::lastReadings(const std::string& sensorName, int limit) {
    std::vector<SensorRecord> result;

    sqlite3_reset(stmtLastReadings_);
    sqlite3_bind_text(stmtLastReadings_, 1, sensorName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmtLastReadings_, 2, limit);

    while (sqlite3_step(stmtLastReadings_) == SQLITE_ROW) {
        SensorRecord rec;
        // timestamp als TEXT lesen und parsen
        const char* ts = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastReadings_, 0));
        std::tm tm = {};
        std::istringstream ss(ts);
        ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
        auto tp = std::chrono::system_clock::from_time_t(std::mktime(&tm));

        rec.timestamp   = tp;
        rec.sensorName  = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastReadings_, 1));
        rec.sensorType  = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastReadings_, 2));
        rec.value       = sqlite3_column_double(stmtLastReadings_, 3);

        result.push_back(rec);
    }
    return result;
}

std::vector<AlarmRecord> Database::lastAlarms(int limit) {
    std::vector<AlarmRecord> result;

    sqlite3_reset(stmtLastAlarms_);
    sqlite3_bind_int(stmtLastAlarms_, 1, limit);

    while (sqlite3_step(stmtLastAlarms_) == SQLITE_ROW) {
        AlarmRecord rec;
        const char* ts = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastAlarms_, 0));
        std::tm tm = {};
        std::istringstream ss(ts);
        ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
        rec.timestamp  = std::chrono::system_clock::from_time_t(std::mktime(&tm));
        rec.sensorName = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastAlarms_, 1));
        rec.sensorType = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastAlarms_, 2));
        rec.value      = sqlite3_column_double(stmtLastAlarms_, 3);
        rec.level      = reinterpret_cast<const char*>(sqlite3_column_text(stmtLastAlarms_, 4));

        result.push_back(rec);
    }
    return result;
}

// ============================================================
// Aggregation
// ============================================================

double Database::avgReading(const std::string& sensorName, int lastN) {
    sqlite3_reset(stmtAvgReading_);
    sqlite3_bind_text(stmtAvgReading_, 1, sensorName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmtAvgReading_, 2, lastN);
    if (sqlite3_step(stmtAvgReading_) == SQLITE_ROW && sqlite3_column_type(stmtAvgReading_, 0) != SQLITE_NULL) {
        return sqlite3_column_double(stmtAvgReading_, 0);
    }
    return 0.0;
}

double Database::minReading(const std::string& sensorName, int lastN) {
    sqlite3_reset(stmtMinReading_);
    sqlite3_bind_text(stmtMinReading_, 1, sensorName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmtMinReading_, 2, lastN);
    if (sqlite3_step(stmtMinReading_) == SQLITE_ROW && sqlite3_column_type(stmtMinReading_, 0) != SQLITE_NULL) {
        return sqlite3_column_double(stmtMinReading_, 0);
    }
    return 0.0;
}

double Database::maxReading(const std::string& sensorName, int lastN) {
    sqlite3_reset(stmtMaxReading_);
    sqlite3_bind_text(stmtMaxReading_, 1, sensorName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmtMaxReading_, 2, lastN);
    if (sqlite3_step(stmtMaxReading_) == SQLITE_ROW && sqlite3_column_type(stmtMaxReading_, 0) != SQLITE_NULL) {
        return sqlite3_column_double(stmtMaxReading_, 0);
    }
    return 0.0;
}

// ============================================================
// Metriken
// ============================================================

int Database::totalReadings() {
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM sensor_readings", -1, &stmt, nullptr);
    if (rc != SQLITE_OK) return -1;
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return count;
}

int Database::totalAlarms() {
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM alarm_events", -1, &stmt, nullptr);
    if (rc != SQLITE_OK) return -1;
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return count;
}

size_t Database::fileSize() {
    const char* path = sqlite3_db_filename(db_, "main");
    if (!path) return 0;
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return st.st_size;
}
