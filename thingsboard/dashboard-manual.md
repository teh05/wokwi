# Dashboard ThingsBoard — Widget Manual (5 menit)

Setelah device `tilapia-wokwi` mengirim telemetry, buat dashboard:

## 1. Buat dashboard
- **Dashboards** → **+** → Title: `Tilapia Pond` → **Add**

## 2. Chart historis (3 sensor)
- **Edit dashboard** (pensil) → **Add widget**
- **Charts** → **Time series chart**
- **Device:** tilapia-wokwi
- **Series A:** `temperature` (label: Temperature °C, range 22–80)
- **Add series** → `ph` (pH, range 4–10)
- **Add series** → `tds` (TDS ppm / turbidity)
- **Time window:** Last 1 hour
- **Add**

## 3. Status aktuator (real-time)
- **Add widget** → **Cards** → **Entities table** atau **Status card**
- Device: tilapia-wokwi
- Keys: `pump`, `alarm`, `trendAlert`, `turbidAlert`, `phAcidAlert`, `phBaseAlert`
- **Add**

## 4. Alarm indicator (opsional)
- **Add widget** → **Alarm widgets** → **Alarms table** (jika rule alarm dibuat nanti)

## 5. Simpan & fullscreen
- **Save** → buka fullscreen untuk demo video

## Screenshot untuk laporan
1. Diagram Wokwi + OLED
2. Serial: `MQTT connected` + `TB -> {...}`
3. Dashboard dengan grafik bergerak saat pot digeser
