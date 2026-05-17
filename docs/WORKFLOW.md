# Tilapia IoT — End-to-End Workflow (Mermaid)

## 1. System architecture

```mermaid
flowchart TB
    subgraph Wokwi["Wokwi Simulator"]
        ESP["ESP32 Firmware"]
        S1["Potentiometer\n(Temperature)"]
        S2["Potentiometer\n(pH)"]
        S3["Potentiometer\n(TDS)"]
        A1["Relay + DC Motor\n(Water Pump)"]
        A2["Buzzer\n(Alarm)"]
        OLED["SSD1306 OLED\n(Local Dashboard)"]
        GW["IoT Gateway"]
    end

    subgraph Edge["Edge Layer (ESP32)"]
        READ["Read Sensors"]
        ML["Trend ML Logic\n5-sample pH window"]
        RULE["Threshold pH < 6.5"]
        ACT["Actuate Pump + Alarm"]
    end

    subgraph Cloud["ThingsBoard Docker"]
        MQTT["MQTT Broker :1883"]
        DB[(PostgreSQL)]
        DASH["Web Dashboard\nCharts + Status"]
    end

    S1 --> ESP
    S2 --> ESP
    S3 --> ESP
    ESP --> READ
    READ --> ML
    READ --> RULE
    ML --> ACT
    RULE --> ACT
    ACT --> A1
    ACT --> A2
    READ --> OLED
    ESP --> GW
    GW -->|telemetry JSON| MQTT
    MQTT --> DB
    DB --> DASH
```

## 2. Runtime sequence (one loop cycle)

```mermaid
sequenceDiagram
    autonumber
    participant Pot as pH / TDS Pots
    participant ESP as ESP32
    participant Edge as Edge + Trend ML
    participant Act as Pump / Buzzer
    participant OLED as OLED Display
    participant GW as Wokwi IoT Gateway
    participant TB as ThingsBoard MQTT

    Pot->>ESP: Analog + 1-Wire read
    ESP->>Edge: pushPh() + detectNegativeTrend()
    Edge->>Edge: critical OR trend?
    alt pH < 6.5 OR 5-step negative trend
        Edge->>Act: Relay ON, Buzzer ON
    else normal
        Edge->>Act: OFF
    end
    ESP->>OLED: Update T, pH, TDS, status
    ESP->>GW: MQTT publish (every 3s)
    GW->>TB: v1/devices/me/telemetry
    TB-->>TB: Store + Dashboard charts
```

## 3. Machine learning (trend simulation) flow

```mermaid
flowchart LR
    A["New pH sample"] --> B["Ring buffer\n5 values"]
    B --> C{"5 consecutive\ndrops >= 0.02?"}
    C -->|Yes| D["trendAlert = true"]
    C -->|No| E["trendAlert = false"]
    F{"pH < 6.5?"} --> G{"OR"}
    D --> G
    E --> G
    G -->|Yes| H["Pump ON\nAlarm ON"]
    G -->|No| I["Pump OFF\nAlarm OFF"]
```

## 4. Deployment & demo workflow

```mermaid
flowchart TD
    Start([Start]) --> Docker["docker compose up -d"]
    Docker --> UI["Open localhost:8080\nLogin tenant"]
    UI --> Dev["Create device tilapia-wokwi\nCopy access token"]
    Dev --> CFG["config.h: MQTT_HOST + token"]
    CFG --> Build["pio run / Ctrl+Shift+B"]
    Build --> Sim["Wokwi: Start Simulator\nEnable IoT Gateway"]
    Sim --> Test1["Demo: pH pot down\nPump + buzzer auto"]
    Sim --> Test2["Demo: 5 small pH steps\ntrendAlert triggers"]
    Test2 --> TB["ThingsBoard dashboard\nlive + history charts"]

```

## 5. Data model (telemetry keys)

| Key | Type | Source |
|-----|------|--------|
| `temperature` | float | Pot GPIO32 (22–34 °C) |
| `ph` | float | Pot GPIO34 |
| `tds` | float | Pot GPIO35 |
| `pump` | boolean | Edge output |
| `alarm` | boolean | Edge output |
| `trendAlert` | boolean | ML trend detector |
