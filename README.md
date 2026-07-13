# AtomS3R Proto

M5Stack AtomS3R experiments and small demos.

## Samples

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
