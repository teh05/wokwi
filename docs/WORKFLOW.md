# Tilapia IoT — System Architecture & Workflow

Diagram di dokumen ini memakai sintaks Mermaid yang kompatibel dengan **GitHub** dan [Mermaid Live Editor](https://mermaid.live).  
Gunakan bab **1–3** untuk laporan (System Architecture, Workflow, Automation Logic).

---

## 1. System Architecture Diagram

Arsitektur berlapis: **Perangkat (Wokwi)** → **Edge (ESP32)** → **Cloud (ThingsBoard)** → **Aplikasi (Dashboard)**.

```mermaid
flowchart TB
    subgraph L1["Layer 1 — Physical / Simulation (Wokwi)"]
        S_TEMP["Sensor: Temperature<br/>Pot GPIO32"]
        S_PH["Sensor: pH<br/>Pot GPIO34"]
        S_TDS["Sensor: TDS<br/>Pot GPIO35"]
        ESP["ESP32 DevKit<br/>sketch.ino"]
        S_TEMP --> ESP
        S_PH --> ESP
        S_TDS --> ESP
    end

    subgraph L2["Layer 2 — Edge (on ESP32)"]
        READ["readSensors()"]
        EDGE["runEdgeLogic()<br/>threshold + trend ML"]
        ACT["Actuators<br/>Pump, Buzzer, LEDs"]
        OLED["Local dashboard<br/>SSD1306 OLED"]
        ESP --> READ
        READ --> EDGE
        EDGE --> ACT
        READ --> OLED
    end

    subgraph L3["Layer 3 — Cloud (Docker)"]
        MQTT["MQTT broker :1883"]
        TB["ThingsBoard CE"]
        DB[("PostgreSQL")]
        MQTT --> TB
        TB --> DB
    end

    subgraph L4["Layer 4 — Application"]
        WEB["Web UI :8080<br/>Charts, Latest telemetry"]
        DB --> WEB
    end

    ESP -->|"WiFi + MQTT JSON<br/>every 2s"| MQTT
```

**Komponen utama**

| Layer | Komponen | File / teknologi |
|-------|----------|------------------|
| Sensor | 3× potentiometer (T, pH, TDS) | `diagram.json`, GPIO 32/34/35 |
| Edge | Threshold + trend buffer (5 sampel pH) | `sketch.ino` → `runEdgeLogic()` |
| Cloud | ThingsBoard + PostgreSQL | `docker/docker-compose.yml` |
| Aplikasi | Dashboard tenant | http://localhost:8080 |

---

## 2. Main Data Flow (Sensor → Storage → Application)

Alur data utama dari pembacaan sensor hingga tampilan di aplikasi cloud.

```mermaid
flowchart LR
    A["1. Sensor layer<br/>ADC read 12-bit"] --> B["2. Edge processing<br/>normalize + alerts"]
    B --> C["3. Local output<br/>OLED + actuators"]
    B --> D["4. Telemetry JSON<br/>MQTT publish"]
    D --> E["5. Cloud storage<br/>ThingsBoard + PostgreSQL"]
    E --> F["6. Application<br/>Dashboard widgets"]
```

**Detail per tahap**

| Tahap | Input | Proses | Output |
|-------|--------|--------|--------|
| 1. Sensor | Analog GPIO 32/34/35 | `adcToTemp`, `adcToPh`, `adcToTds` | `tele.temperature`, `tele.ph`, `tele.tds` |
| 2. Edge | Nilai sensor | `pushPh`, `detectNegativeTrend`, threshold | `pump`, `alarm`, flags alert |
| 3. Local | Status edge | `drawDisplay`, `setActuators` | OLED + pompa/buzzer/LED |
| 4. Network | Struct `Telemetry` | `publishTelemetry()` → topic `v1/devices/me/telemetry` | JSON over MQTT |
| 5. Storage | MQTT ingest | ThingsBoard rule engine / time-series | Histori di DB |
| 6. Application | Query TB API/UI | Time series + latest telemetry | Grafik & status operator |

---

## 3. Flowchart / Workflow (Runtime)

Siklus operasi firmware (setiap iterasi `loop()`).

```mermaid
flowchart TD
    START([Power on / setup]) --> WIFI[Connect WiFi Wokwi-GUEST]
    WIFI --> MQTT_TRY[Connect MQTT ThingsBoard]
    MQTT_TRY --> LOOP{loop every ~ms}

    LOOP --> BUZZ[updateBuzzer + LED flip-flop]
    BUZZ --> T500{500 ms elapsed?}
    T500 -->|yes| READ[readSensors]
    T500 -->|no| T2K
    READ --> EDGE[runEdgeLogic]
    EDGE --> T2K{2000 ms elapsed?}
    T2K -->|yes| PUB[publishTelemetry MQTT]
    T2K -->|no| DISP
    PUB --> DISP{300 ms + displayDirty?}
    DISP -->|yes| OLED[drawDisplay]
    DISP -->|no| RETRY
    OLED --> RETRY{MQTT disconnected?}
    RETRY -->|yes, 10s| MQTT_TRY
    RETRY -->|no| LOOP
    MQTT_TRY --> LOOP
```

**Sequence diagram (satu siklus sensor)**

```mermaid
sequenceDiagram
    participant Pot as Sensors 3x Pot
    participant ESP as ESP32
    participant Edge as Edge Logic
    participant Act as Actuators
    participant Disp as OLED
    participant TB as ThingsBoard MQTT

    Pot->>ESP: analogRead every 500ms
    ESP->>Edge: pushPh + detectNegativeTrend
    Edge->>Edge: evaluate thresholds
    alt badWater true
        Edge->>Act: pump ON alarm ON
    else normal
        Edge->>Act: pump OFF alarm OFF
    end
    ESP->>Disp: update status lines
    ESP->>TB: publish JSON every 2000ms
    TB->>TB: store time-series
```

---

## 4. Automation Logic Description

Keputusan otomatis **hanya di edge** (ESP32). Cloud tidak mengontrol aktuator dalam proyek ini.

```mermaid
flowchart TD
    IN([New sensor sample]) --> P[pushPh to ring buffer size 5]
    P --> T{trendAlert?<br/>5 drops >= 0.02 pH}
    P --> A{phAcidAlert?<br/>pH le 4 OR pH lt 6.5}
    P --> B{phBaseAlert?<br/>pH ge 8}
    P --> U{turbidAlert?<br/>TDS ge 900 ppm}
    P --> H{tempHighAlert?<br/>T gt 34 C}

    T --> DECIDE{any alert true?}
    A --> DECIDE
    B --> DECIDE
    U --> DECIDE
    H --> DECIDE

    DECIDE -->|yes| ON[pump ON relay<br/>alarm ON buzzer LEDs]
    DECIDE -->|no| OFF[pump OFF alarm OFF]
```

**Tabel threshold (sesuai `sketch.ino`)**

| Alert flag | Kondisi | Aktuator |
|------------|---------|----------|
| `phAcidAlert` | pH ≤ 4.0 **atau** pH < 6.5 | ON |
| `phBaseAlert` | pH ≥ 8.0 | ON |
| `turbidAlert` | TDS ≥ 900 ppm | ON |
| `tempHighAlert` | suhu > 34 °C | ON |
| `trendAlert` | 5 sampel pH turun berturut ≥ 0.02 | ON |
| Normal | semua false | OFF |

**Telemetry keys ke cloud** (mirror status edge):

`temperature`, `ph`, `tds`, `pump`, `alarm`, `trendAlert`, `turbidAlert`, `phAcidAlert`, `phBaseAlert`, `tempHighAlert`

---

## 5. Edge Computing & Machine Learning (Trend)

Bagian **edge** dan **ML simulation** (bukan model deep learning; deteksi tren lokal).

```mermaid
flowchart LR
    subgraph EDGE_BOX["Edge computing on ESP32"]
        R[readSensors 500ms]
        E[runEdgeLogic]
        R --> E
    end

    subgraph ML_BOX["ML simulation trend detector"]
        BUF[Ring buffer 5 pH samples]
        CMP[Compare consecutive drops]
        FLAG[trendAlert boolean]
        BUF --> CMP --> FLAG
    end

    E --> BUF
    FLAG --> E
    E --> ACT2[Actuators immediate<br/>no cloud wait]
```

**Alur ML trend (ringkas)**

1. Setiap baca sensor → `pushPh(ph)` masuk buffer melingkar (5 nilai).
2. `detectNegativeTrend()` → true jika **5 penurunan berturut** masing-masing ≥ 0.02 pH.
3. `trendAlert` digabung OR dengan threshold → `setActuators(badWater)`.
4. Telemetri (termasuk `trendAlert`) dikirim ke cloud **setelah** keputusan edge (cloud hanya memonitor).

---

## 6. IoT Security — Status Proyek

### 6.1 Yang sudah ada (minimal)

| Item | Implementasi |
|------|----------------|
| Device access token | ThingsBoard token sebagai MQTT username (`TB_ACCESS_TOKEN`) |
| Placeholder guard | Publish dilewati jika token masih default (`mqttReady()`) |

### 6.2 Belum diimplementasi (untuk laporan / rencana)

Diagram berikut menandai **celah keamanan** (garis putus-putus = belum ada di kode saat ini).

```mermaid
flowchart TB
    subgraph NOW["Implemented today"]
        ESP2[ESP32 firmware]
        MQTT_PLAIN[MQTT port 1883 plain]
        TOKEN[Access token in config.h]
        TB2[ThingsBoard tenant login]
        ESP2 --> MQTT_PLAIN --> TB2
    end

    subgraph FUTURE["Not implemented — recommended"]
        TLS[MQTT over TLS port 8883]
        CERT[Device X.509 certificate]
        ENC[Encrypt credentials / secure element]
        WPA[Production WPA2-Enterprise WiFi]
        RBAC[Fine-grained RBAC on dashboard]
        AUDIT[Audit log and anomaly detection]
        OTA[Signed OTA firmware updates]
    end

    ESP2 -.->|missing| TLS
    MQTT_PLAIN -.->|missing| TLS
    TOKEN -.->|missing| ENC
    ESP2 -.->|missing| WPA
    TB2 -.->|missing| RBAC
    TB2 -.->|missing| AUDIT
    ESP2 -.->|missing| OTA
    TLS -.-> CERT
```

**Tabel gap keamanan (untuk bab Security di laporan PDF)**

| Aspek | Status | Risiko | Rencana perbaikan |
|-------|--------|--------|-------------------|
| MQTT encryption | Belum (1883 plaintext) | Sniffing di jaringan LAN | Aktifkan TLS / port 8883 di ThingsBoard |
| Token storage | Plain text di `config.h` | Kebocoran dari repo/backup | Env var, secrets manager, atau flash terenkripsi |
| WiFi | Wokwi-GUEST terbuka | Hanya acceptable di simulasi | WPA2 + credential terpisah di deployment nyata |
| Mutual auth | Hanya token device | Spoofing device | Sertifikat per device + CA |
| Cloud → device control | Tidak ada RPC subscribe | N/A (actuator purely local) | Jika ditambah, wajib signed commands |
| Dashboard access | Default tenant/password demo | Unauthorized UI access | Ganti password, HTTPS reverse proxy |
| Integrity firmware | Tidak ada secure boot / OTA sign | Tampered firmware | Signed OTA pipeline |
| Data privacy | Semua telemetri terbuka di tenant | Kebocoran data operasional | Tenant isolation, enkripsi at-rest |

---

## 7. Deployment Workflow (Demo & Testing)

```mermaid
flowchart TD
    A([Start]) --> B[docker compose up -d]
    B --> C[Open localhost:8080 login tenant]
    C --> D[Create device tilapia-wokwi copy token]
    D --> E[Edit config.h MQTT_HOST and TB_ACCESS_TOKEN]
    E --> F[pio run then Wokwi Start Simulator]
    F --> G[Test automation move pH TDS pots]
    G --> H[Verify OLED actuators Serial log]
    H --> I[Verify ThingsBoard Latest telemetry and charts]
    I --> J([Ready for report screenshots and video])
```

---

## 8. Data Model (Telemetry)

| Key | Type | Source |
|-----|------|--------|
| `temperature` | float | Pot GPIO32 (22–80 °C) |
| `ph` | float | Pot GPIO34 (4–10) |
| `tds` | float | Pot GPIO35 (0–2500 ppm) |
| `pump` | boolean | Edge actuator state |
| `alarm` | boolean | Edge buzzer state |
| `trendAlert` | boolean | ML trend detector |
| `turbidAlert` | boolean | TDS ≥ 900 |
| `phAcidAlert` | boolean | pH acid rules |
| `phBaseAlert` | boolean | pH ≥ 8 |
| `tempHighAlert` | boolean | T > 34 °C |

---

## Tips render di GitHub

- Pastikan blok kode dimulai dengan **tiga backtick + `mermaid`** tanpa spasi tambahan.
- Jika diagram tidak muncul di preview lokal, buka file di GitHub atau paste ke https://mermaid.live .
- Hindari mengedit label node dengan karakter `"` di dalam teks; gunakan `<br/>` untuk baris baru.
