# Tilapia Pond IoT — Wokwi + ESP32 + ThingsBoard

Sistem monitoring dan automation kualitas air kolam tilapia berbasis simulator **Wokwi** (ESP32), dengan **edge logic** di perangkat, simulasi **machine learning** (deteksi tren pH), dan integrasi cloud **ThingsBoard** via MQTT.

**Assignment 2:** IoT Smart System with Cloud / Edge / Machine Learning

---

## Demo Video

Tonton demonstrasi sistem (simulasi, automation, dashboard):

**[https://youtu.be/u9Hop2SqEZk](https://youtu.be/u9Hop2SqEZk)**

---

## Fitur Utama

| Fitur | Keterangan |
|-------|------------|
| 3 sensor virtual | Suhu, pH, TDS (potentiometer) |
| 5 aktuator | Pompa (relay), buzzer, 2× LED alarm |
| Automation | Aktuator otomatis berdasarkan threshold |
| Edge processing | Keputusan di ESP32 (`runEdgeLogic`) |
| ML simulation | Deteksi tren penurunan pH (buffer 5 sampel) |
| Dashboard lokal | OLED SSD1306 |
| Cloud | ThingsBoard CE (Docker) — MQTT telemetry |
| Dashboard cloud | Widget grafik *Tilapia Pond* |

---

## System Architecture

```mermaid
flowchart TB
    subgraph L1["Layer 1 — Wokwi Simulation"]
        S_TEMP["Temperature Pot GPIO32"]
        S_PH["pH Pot GPIO34"]
        S_TDS["TDS Pot GPIO35"]
        ESP["ESP32 sketch.ino"]
        S_TEMP --> ESP
        S_PH --> ESP
        S_TDS --> ESP
    end

    subgraph L2["Layer 2 — Edge ESP32"]
        READ["readSensors"]
        EDGE["runEdgeLogic threshold + trend ML"]
        ACT["Pump Buzzer LEDs"]
        OLED["SSD1306 OLED"]
        ESP --> READ
        READ --> EDGE
        EDGE --> ACT
        READ --> OLED
    end

    subgraph L3["Layer 3 — Cloud Docker"]
        MQTT["MQTT :1883"]
        TB["ThingsBoard CE"]
        DB[("PostgreSQL")]
        MQTT --> TB
        TB --> DB
    end

    subgraph L4["Layer 4 — Application"]
        WEB["Web Dashboard :8080"]
        DB --> WEB
    end

    ESP -->|"WiFi MQTT every 2s"| MQTT
```

---

## Data Flow (Sensor → Storage → Application)

```mermaid
flowchart LR
    A["1. Sensor ADC"] --> B["2. Edge processing"]
    B --> C["3. OLED + Actuators"]
    B --> D["4. MQTT JSON"]
    D --> E["5. ThingsBoard + DB"]
    E --> F["6. Dashboard charts"]
```

---

## Runtime Workflow (Firmware)

```mermaid
flowchart TD
    START([Power ON]) --> SETUP[setup WiFi MQTT OLED]
    SETUP --> LOOP([loop])
    LOOP --> L1[Buzzer + LED update]
    L1 --> C1{500 ms?}
    C1 -->|yes| READ[readSensors + runEdgeLogic]
    C1 -->|no| C2
    READ --> C2{2000 ms?}
    C2 -->|yes| PUB[publishTelemetry MQTT]
    C2 -->|no| C3
    PUB --> C3[drawDisplay OLED]
    C3 --> LOOP
```

---

## Automation Logic

```mermaid
flowchart TD
    IN([New sensor sample]) --> P[pushPh buffer 5 samples]
    P --> T{trendAlert?}
    P --> A{phAcidAlert?}
    P --> B{phBaseAlert?}
    P --> U{turbidAlert?}
    P --> H{tempHighAlert?}
    T --> DECIDE{any alert?}
    A --> DECIDE
    B --> DECIDE
    U --> DECIDE
    H --> DECIDE
    DECIDE -->|yes| ON[Pump ON Alarm ON]
    DECIDE -->|no| OFF[Pump OFF Alarm OFF]
```

| Kondisi | Threshold |
|---------|-----------|
| pH asam | pH ≤ 4 atau pH < 6.5 |
| pH basa | pH ≥ 8 |
| Keruh | TDS ≥ 900 ppm |
| Panas | suhu > 34 °C |
| Tren ML | 5× penurunan pH ≥ 0.02 |

---

## Sequence Diagram

```mermaid
sequenceDiagram
    participant Pot as Sensors
    participant ESP as ESP32
    participant Edge as Edge Logic
    participant Act as Actuators
    participant OLED as OLED
    participant TB as ThingsBoard

    Pot->>ESP: analogRead 500ms
    ESP->>Edge: runEdgeLogic
    alt bad water
        Edge->>Act: pump ON alarm ON
    else normal
        Edge->>Act: pump OFF
    end
    ESP->>OLED: drawDisplay
    ESP->>TB: MQTT publish 2000ms
```

---

## Edge + ML Trend Detection

```mermaid
flowchart LR
    R[readSensors] --> E[runEdgeLogic]
    E --> BUF[Ring buffer 5 pH]
    BUF --> CMP[detectNegativeTrend]
    CMP --> E
    E --> ACT[Actuators no cloud wait]
```

---

## Quick Start

### 1. Wokwi (web atau VS Code)

File yang dipakai di [wokwi.com](https://wokwi.com):

| File | Wajib |
|------|-------|
| `sketch.ino` | ✅ |
| `diagram.json` | ✅ |
| `libraries.txt` | ✅ |
| `config.h` | ✅ (salin dari `config.example.h`) |

```text
MQTT_HOST = IP PC Anda (ipconfig) — bukan localhost
TB_ACCESS_TOKEN = token device ThingsBoard
```

### 2. ThingsBoard (Docker)

```powershell
cd docker
docker compose up -d
```

- UI: http://localhost:8080  
- Login default: `tenant@thingsboard.org` / `tenant`  
- Buat device: `tilapia-wokwi` → copy access token ke `config.h`

Panduan lengkap: [`docker/README.md`](docker/README.md)

### 3. Build lokal (VS Code / Cursor)

```powershell
pio run
# F1 → Wokwi: Start Simulator
```

---

## Project Structure

```text
wokwi/
├── sketch.ino              # Firmware utama
├── diagram.json            # Rangkaian Wokwi
├── libraries.txt           # Dependensi Wokwi
├── config.example.h        # Template config (commit ini)
├── config.h                # Token + MQTT host (gitignore)
├── platformio.ini          # Build ESP32
├── wokwi.toml              # Config extension Wokwi lokal
├── docs/
│   └── WORKFLOW.md         # Diagram lengkap + security
├── docker/
│   ├── docker-compose.yml  # ThingsBoard CE
│   └── README.md           # Setup cloud
└── thingsboard/
    └── dashboard-manual.md # Panduan widget dashboard
```

---

## Telemetry Keys (MQTT)

```json
{
  "temperature": 23.6,
  "ph": 6.78,
  "tds": 352,
  "pump": false,
  "alarm": false,
  "trendAlert": false,
  "turbidAlert": false,
  "phAcidAlert": false,
  "phBaseAlert": false,
  "tempHighAlert": false
}
```

Topic: `v1/devices/me/telemetry`

---

## Hardware (Wokwi Virtual)

| Komponen | GPIO / Bus |
|----------|------------|
| Temperature pot | 32 |
| pH pot | 34 |
| TDS pot | 35 |
| Relay / pump | 25 |
| Buzzer | 26 |
| LED red / yellow | 18 / 19 |
| OLED SSD1306 | I2C 21 / 22 |

---

## Dokumentasi Lanjutan

| Dokumen | Isi |
|---------|-----|
| [`docs/WORKFLOW.md`](docs/WORKFLOW.md) | Arsitektur, workflow, automation, ML, security |
| [`docker/README.md`](docker/README.md) | Setup ThingsBoard Docker |
| [`thingsboard/dashboard-manual.md`](thingsboard/dashboard-manual.md) | Widget dashboard |

---

## Status Proyek

| Aspek | Status |
|-------|--------|
| Simulasi Wokwi + sensor | ✅ |
| Automation & edge logic | ✅ |
| ML trend pH | ✅ |
| OLED dashboard | ✅ |
| MQTT / ThingsBoard | ⚠️ Perlu verifikasi jaringan & token |

---

## License & Author

Proyek akademik — ganti `[NAMA]` / `[NIM]` di laporan sesuai data Anda.

**Jangan commit `config.h`** yang berisi access token ke repository publik.
