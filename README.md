# Embedded IoT Monitor

C++17 Embedded-System-Simulation mit Sensor-Reading, Grenzwert-Alarm und Daten-Logging.

## Features

- **3 simulierte Sensoren**: Temperatur, Druck, Vibration
- **Grenzwert-Überwachung** mit 2 Stufen (Warning / Alarm)
- **Event-Loop** wie in echten Embedded-Systemen
- **Ringpuffer + CSV-Logging** (vergleichbar mit SD-Karte im Embedded-Kontext)
- **Callback-basierte Alarmierung** (ISR-ähnlich)
- **Signal-Handler** für sauberes Herunterfahren

## Bauen & Ausführen

```bash
make clean all
make run
```

Ausgabe:
```
╔══════════════════════════════════════════════════╗
║      Embedded IoT Monitor v1.0                  ║
║      C++17 | Event-Loop | Grenzwert-Alarm       ║
╚══════════════════════════════════════════════════╝

  Sensoren aktiv: 3
  Log-Datei: sensor_data.csv
──────────────────────────────────────────────────────
  [06:30:15] Zyklus #5
    Kessel-Temp:   85.32°C
    Leitungsdruck:  6.12 bar
    Motor-Vibration: 2.48 mm/s
```

Abbruch mit `Strg+C`.

## Daten-Log

`sensor_data.csv` — alle Messungen im CSV-Format für Excel/ Python.

## Portfolio

Dieses Projekt zeigt:
- Modernes C++ (C++17: `std::optional`, `std::variant`, Smart Pointer, Lambdas)
- Embedded-Architektur (Event-Loop, Callbacks, Ringbuffer)
- Sensordatenverarbeitung & Grenzwertlogik
- Saubere Trennung von Sensor/Monitor/Logger
- CMake/Makefile — Build-System

Ideal als Referenz für Embedded/IoT-Stellen wie FERCHAU.
