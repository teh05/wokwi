# Import Tilapia dashboard to local ThingsBoard
# Usage: .\import-dashboard.ps1 [-TbUrl "http://localhost:8080"]

param(
    [string]$TbUrl = "http://localhost:8080",
    [string]$User = "tenant@thingsboard.org",
    [string]$Password = "tenant"
)

$ErrorActionPreference = "Stop"
Write-Host "ThingsBoard URL: $TbUrl"
Write-Host "Widget guide: ..\thingsboard\dashboard-manual.md"

# Wait for TB HTTP
for ($i = 1; $i -le 30; $i++) {
    try {
        Invoke-WebRequest -Uri $TbUrl -UseBasicParsing -TimeoutSec 3 | Out-Null
        Write-Host "ThingsBoard is up."
        break
    } catch {
        if ($i -eq 30) { throw "ThingsBoard not reachable at $TbUrl. Run: docker compose up -d" }
        Write-Host "Waiting for ThingsBoard... ($i/30)"
        Start-Sleep -Seconds 5
    }
}

$loginBody = @{ username = $User; password = $Password } | ConvertTo-Json
$login = Invoke-RestMethod -Uri "$TbUrl/api/auth/login" -Method Post `
    -ContentType "application/json; charset=utf-8" -Body $loginBody
$headers = @{ "X-Authorization" = "Bearer $($login.token)" }

$payload = '{"title":"Tilapia Pond","configuration":{"description":"","widgets":{},"states":{"default":{"name":"Default","root":true,"layouts":{"main":{"widgets":{}}}}}}}'
try {
    $result = Invoke-RestMethod -Uri "$TbUrl/api/dashboard" -Method Post `
        -Headers $headers -ContentType "application/json; charset=utf-8" -Body $payload
    Write-Host "Empty dashboard created. Add charts per dashboard-manual.md"
    Write-Host "Open: $TbUrl/dashboards/$($result.id.id)"
} catch {
    Write-Warning "Auto-create skipped. Create manually: Dashboards -> + -> Tilapia Pond"
}
