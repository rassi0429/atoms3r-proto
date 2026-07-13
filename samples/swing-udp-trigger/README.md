# Swing UDP Trigger

AtomS3R firmware for sword-handle motion triggers.

It samples the onboard BMI270, detects fast swings and impacts, then sends UDP JSON packets to the Windows receiver app in `apps/sword-sound-windows`.

## Configure Wi-Fi

Copy the example config:

```powershell
Copy-Item include\config.example.h include\config.h
```

Edit `include/config.h`:

```cpp
#define WIFI_SSID "your-wifi"
#define WIFI_PASSWORD "your-password"
#define UDP_HOST "255.255.255.255"
#define UDP_PORT 4210
```

For lowest latency on a known PC, replace `UDP_HOST` with the Windows PC's IPv4 address.

## Build

```powershell
..\..\.venv\Scripts\pio.exe run
```

## Upload

```powershell
..\..\.venv\Scripts\pio.exe run -t upload
```

## Tuning

Thresholds are in `src/main.cpp`:

- `kSwingGyroThresholdDps`: swing trigger angular velocity.
- `kHitJerkThreshold`: impact trigger acceleration change.
- `kEventCooldownMs`: minimum time between repeated events.
