# AtomS3R Proto

M5Stack AtomS3R experiments and small demos.

## Samples

### Swing UDP Trigger

Path: `samples/swing-udp-trigger`

Reads AtomS3R IMU data, detects sword-like swings and impacts, and sends low-latency UDP packets to a receiver app.

```powershell
cd samples\swing-udp-trigger
..\..\.venv\Scripts\pio.exe run -t upload
```

### Tilt Ball

Path: `samples/tilt-ball`

A 128x128 LCD physics demo. The onboard BMI270 accelerometer controls a ball with friction, wall bounce, and flicker-free drawing through an `M5Canvas` back buffer.

```powershell
cd samples\tilt-ball
..\..\.venv\Scripts\pio.exe run -t upload
```

The sample defaults to `COM3`. If Windows assigns another port, update `upload_port` and `monitor_port` in the sample's `platformio.ini`.

## Development Notes

- PlatformIO is installed in the local `.venv` directory.
- Generated build files live under each sample's `.pio` directory and are ignored by Git.
- AtomS3R uses ESP32-S3-PICO-1-N8R8, 8 MB Flash, 8 MB PSRAM, a 128x128 LCD, and BMI270/BMM150 motion sensors.

## Apps

### Sword Sound Windows

Path: `apps/sword-sound-windows`

WPF UDP receiver with packet logs, realtime IMU graphs, trigger indicators, threshold controls, and WAV playback.

```powershell
& "C:\Program Files\dotnet\dotnet.exe" run --project apps\sword-sound-windows
```

You can test the app without hardware:

```powershell
.\tools\send-test-swing-packets.ps1
```
