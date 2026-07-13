# Tilt Ball

Small physics demo for M5Stack AtomS3R.

The onboard BMI270 accelerometer drives a ball around the 128x128 LCD. The demo includes simple velocity integration, friction, wall bounce, a button reset, and double-buffered drawing with `M5Canvas` to avoid flicker.

## Build

```powershell
..\..\.venv\Scripts\pio.exe run
```

## Upload

```powershell
..\..\.venv\Scripts\pio.exe run -t upload
```

The project defaults to `COM3`. Change `upload_port` and `monitor_port` in `platformio.ini` if Windows assigns a different port.

## Controls

- Tilt the AtomS3R to move the ball.
- Press the AtomS3R button to reset the ball to the center.
