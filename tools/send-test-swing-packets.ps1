param(
  [string]$HostName = "127.0.0.1",
  [int]$Port = 4210,
  [int]$Seconds = 20
)

$udp = [System.Net.Sockets.UdpClient]::new()
$endpoint = [System.Net.IPEndPoint]::new([System.Net.IPAddress]::Parse($HostName), $Port)
$seq = 0
$start = Get-Date

try {
  while (((Get-Date) - $start).TotalSeconds -lt $Seconds) {
    $elapsed = ((Get-Date) - $start).TotalMilliseconds
    $wave = [Math]::Sin($elapsed / 180.0)
    $gyro = [Math]::Abs($wave) * 520.0
    $accel = 1.0 + [Math]::Abs([Math]::Sin($elapsed / 370.0)) * 0.4
    $jerk = [Math]::Abs([Math]::Cos($elapsed / 260.0)) * 22.0
    $type = "telemetry"
    $power = [Math]::Min($gyro / 700.0, 1.0)

    if (($seq % 50) -eq 10) {
      $type = "swing"
      $gyro = 620.0
      $power = 0.85
    } elseif (($seq % 80) -eq 30) {
      $type = "hit"
      $jerk = 58.0
      $power = 0.9
    }

    $json = "{{""type"":""{0}"",""seq"":{1},""ms"":{2},""gyro"":{3:N2},""accel"":{4:N3},""jerk"":{5:N3},""power"":{6:N3},""ax"":0.0,""ay"":0.0,""az"":1.0,""gx"":{3:N2},""gy"":0.0,""gz"":0.0}}" -f $type,$seq,[int]$elapsed,$gyro,$accel,$jerk,$power
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($json)
    [void]$udp.Send($bytes, $bytes.Length, $endpoint)
    $seq++
    Start-Sleep -Milliseconds 20
  }
}
finally {
  $udp.Dispose()
}
