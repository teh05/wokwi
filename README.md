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

## Evidence: Machine Learning Simulation (di `sketch.ino`)

Assignment meminta **Machine Learning Simulation** — pada proyek ini diimplementasikan sebagai **deteksi tren adaptif** (bukan neural network): sistem mempelajari pola **penurunan pH beruntun** dari riwayat 5 sampel terakhir, lalu memicu alarm sebelum pH mencapai ambang kritis.

**File evidence:** [`sketch.ino`](sketch.ino)

| Bagian ML | Fungsi / simbol | Baris (approx.) | Peran |
|-----------|-----------------|-----------------|-------|
| Parameter ML | `TREND_WINDOW`, `TREND_MIN_DROP` | 54–55 | Ukuran jendela & sensitivitas tren |
| State / memory | `phHistory[]`, `phHead`, `phCount` | 88–90 | Ring buffer 5 nilai pH |
| Input data | `pushPh()` | 116–120 | Simpan sampel pH baru |
| **Core ML logic** | `detectNegativeTrend()` | 122–130 | Klasifikasi: tren turun atau tidak |
| Integrasi edge | `runEdgeLogic()` | 186–197 | `trendAlert` → aktuator |
| Output cloud | `publishTelemetry()` | 243–251 | Kirim `trendAlert` ke ThingsBoard |
| Output lokal | `drawDisplay()` | 293 | Tampilkan `Trend!` di OLED |

### 1. Parameter & buffer (memori tren)

```cpp
// sketch.ino — baris 54-55, 77, 88-90
static const int TREND_WINDOW = 5;
static const float TREND_MIN_DROP = 0.02f;

struct Telemetry {
  // ...
  bool trendAlert = false;
};

float phHistory[TREND_WINDOW];
uint8_t phCount = 0;
uint8_t phHead = 0;
```

### 2. Menyimpan sampel pH (feature collection)

```cpp
// sketch.ino — baris 116-120
static void pushPh(float ph) {
  phHistory[phHead] = ph;
  phHead = (phHead + 1) % TREND_WINDOW;
  if (phCount < TREND_WINDOW) phCount++;
}
```

### 3. Deteksi tren — inti simulasi ML

**Aturan:** `true` jika buffer penuh (5 sampel) **dan** setiap pasangan berurutan turun minimal `0.02` pH.

```cpp
// sketch.ino — baris 122-130
static bool detectNegativeTrend() {
  if (phCount < TREND_WINDOW) return false;
  for (int i = 0; i < TREND_WINDOW - 1; i++) {
    int a = (phHead + i) % TREND_WINDOW;
    int b = (phHead + i + 1) % TREND_WINDOW;
    if (phHistory[a] - phHistory[b] < TREND_MIN_DROP) return false;
  }
  return true;
}
```

### 4. Keputusan edge + automation (ML memicu aktuator)

```cpp
// sketch.ino — baris 186-197
static void runEdgeLogic() {
  pushPh(tele.ph);
  tele.trendAlert = detectNegativeTrend();   // <-- hasil ML
  // ... threshold pH, TDS, suhu ...
  const bool badWater = tele.phAcidAlert || tele.phBaseAlert || tele.turbidAlert ||
                        tele.trendAlert || tele.tempHighAlert;  // ML OR threshold
  setActuators(badWater);
}
```

Dipanggil setiap pembacaan sensor:

```cpp
// sketch.ino — baris 258-262
static void readSensors() {
  tele.ph = adcToPh(analogRead(PIN_PH_ADC));
  runEdgeLogic();   // ML + automation di sini
}
```

### 5. Evidence output — Serial, OLED, Cloud

**MQTT / Serial** — flag `trendAlert` dikirim ke ThingsBoard:

```cpp
// sketch.ino — baris 243-251
snprintf(buf, sizeof(buf),
  "{\"temperature\":%.1f,\"ph\":%.2f,\"tds\":%.0f,"
  "\"pump\":%s,\"alarm\":%s,\"trendAlert\":%s,...}",
  tele.temperature, tele.ph, tele.tds,
  tele.pump ? "true" : "false", tele.alarm ? "true" : "false",
  tele.trendAlert ? "true" : "false", ...);
```

**OLED** — indikator visual ML:

```cpp
// sketch.ino — baris 293
if (tele.trendAlert) display.println(F("Trend!"));
```

### Cara uji di Wokwi (bukti simulasi)

1. Jalankan simulator, biarkan pH normal (~6.5–7).
2. Geser pot **pH turun sedikit** (≈0.03–0.05) **5 kali berturut** (setiap ~0.5 s).
3. Perhatikan evidence:
   - Serial: `trendAlert` implicit via `pump=1` dan JSON `"trendAlert":true`
   - OLED: baris **`Trend!`**
   - ThingsBoard: key **`trendAlert`** = `true` di Latest telemetry

Ini memenuhi konsep **adaptive / trend-based decision logic** untuk assignment ML simulation.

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
