# E2E Status — Tilapia Wokwi (siap demo)

Last verified: rebuild OK, ThingsBoard Docker OK, MQTT OK.

## Verified automatically

| Step | Status |
|------|--------|
| `config.h` token set | OK |
| `MQTT_HOST` = `192.168.43.130` (your LAN IP from ipconfig) | OK |
| `pio run` firmware build | SUCCESS |
| Docker ThingsBoard | Running (ports 8080, 1883) |
| ThingsBoard UI http://localhost:8080 | HTTP 200 |
| Device `tilapia-wokwi` | Exists |
| MQTT publish with token | rc=0 |
| Dashboard created | http://localhost:8080/dashboards/fadbde70-51e5-11f1-9d30-853455afbc40 |

## Your last 3 steps (Wokwi)

1. **Ctrl+Shift+B** (if not since last config change)
2. **F1** → `Wokwi: Start Simulator`
3. Enable **IoT Gateway** in Wokwi panel

Serial should show:
```text
MQTT connected
TB -> {"temperature":...}
```

## Dashboard widgets

Open dashboard URL above → **Edit** → add widgets per `thingsboard/dashboard-manual.md`:
- Time series: `temperature`, `ph`, `tds`
- Status: `pump`, `alarm`, `trendAlert`

## If MQTT fails from Wokwi only

- Confirm `ipconfig` IPv4 still `192.168.43.130` (hotspot IP can change)
- Update `config.h` → rebuild → restart simulator
- Allow Windows Firewall: TCP **1883**

## Demo triggers

- pH pot below 6.5 → pump + buzzer ON
- Lower pH slowly 5× (~2s apart) → `trendAlert` ON
