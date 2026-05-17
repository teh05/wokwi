# ThingsBoard Docker — Panduan Tilapia Wokwi

## 1. Jalankan ThingsBoard

Buka PowerShell di folder ini:

```powershell
cd E:\Study\wokwi\docker
docker compose up -d
```

**Pertama kali:** tunggu 2–5 menit (download image + inisialisasi DB).

Cek status:

```powershell
docker compose ps
docker compose logs -f thingsboard
```

Tunggu sampai log menampilkan aplikasi sudah started / listening.

## 2. Buka Web UI

| Item | Nilai |
|------|--------|
| URL | http://localhost:8080 |
| Login | `tenant@thingsboard.org` |
| Password | `tenant` |

## 3. Buat device & token

1. **Entities** → **Devices** → **+** (Add device)
2. Name: `tilapia-wokwi` → Save
3. Klik device → **Copy access token**
4. Buka `E:\Study\wokwi\config.h` (salin dari `config.example.h` jika belum ada)
5. Tempel token ke `TB_ACCESS_TOKEN`
6. Set `MQTT_HOST` = **IPv4 PC Anda** (bukan `localhost`)

   ```powershell
   ipconfig
   # contoh: 192.168.1.10
   ```

7. Rebuild firmware: `Ctrl+Shift+B` di Cursor
8. Wokwi: **F1** → **Wokwi: Start Simulator**
9. Aktifkan **IoT Gateway** di panel Wokwi

## 4. Import dashboard (grafik historis)

**Opsi A — Script (cepat)**

```powershell
cd E:\Study\wokwi\docker
.\import-dashboard.ps1
```

**Opsi B — Manual**

1. **Dashboards** → **+** → Create new dashboard → `Tilapia Pond`
2. **Edit** → Add widget:
   - **Charts** → Timeseries → keys: `temperature`, `ph`, `tds`
   - **Cards** → Entities table / Indicator → keys: `pump`, `alarm`, `trendAlert`
3. Save

## 5. Uji MQTT

Serial Monitor Wokwi harus menampilkan:

```text
MQTT to ThingsBoard... connected
Telemetry -> {"temperature":...,"ph":...,"tds":...,"pump":...}
```

Di ThingsBoard: device → **Latest telemetry** & dashboard grafik bergerak saat pot digeser.

## 6. Stop / start ulang

```powershell
docker compose stop
docker compose start
docker compose down      # stop + hapus container (data volume tetap)
docker compose down -v   # HAPUS semua data DB
```

## Troubleshooting

| Masalah | Solusi |
|---------|--------|
| Port 8080 sudah dipakai | Ubah `"9090:8080"` jadi `"8081:9090"` di docker-compose.yml |
| MQTT rc=-2 | `MQTT_HOST` salah; pakai IP LAN, bukan localhost |
| UI belum bisa dibuka | Tunggu 3–5 menit; cek `docker compose logs` |
| Firewall | Izinkan inbound TCP **1883** dan **8080** |
