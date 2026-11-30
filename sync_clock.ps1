# Auto-detect port for CJMCU Beetle (VID_2341) or ESP32-S3 (VID_303A)
#  to run: powershell D:\Repos\Labs\esp32clock\sync_clock.ps1

$portName = (Get-CimInstance Win32_SerialPort | Where-Object { $_.PNPDeviceID -match 'VID_2341|VID_303A' } | Select-Object -First 1).DeviceID

if ($portName) {
    # Explicitly get true UTC epoch and add +8 hours for HKT
    $epoch = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds() + (8 * 3600)
    $port = New-Object System.IO.Ports.SerialPort $portName, 115200, None, 8, One
    $port.DtrEnable = $false   # Prevents resetting the board while it's running!
    $port.RtsEnable = $false
    $port.Open()
    $port.Write("T$epoch`n")
    Start-Sleep -Milliseconds 100
    $port.Close()
}