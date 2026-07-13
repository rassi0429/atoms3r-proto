# Swing UDP Protocol

AtomS3R sends newline-free UTF-8 JSON datagrams over UDP.

Default port: `4210`

The Windows app can also send config datagrams back to the AtomS3R on the same UDP port.

## Packet Types

### Telemetry

Sent periodically for debugging and graphing.

```json
{"type":"telemetry","seq":12,"ms":3456,"gyro":81.2,"accel":1.03,"jerk":0.42,"power":0.18,"ax":0.01,"ay":0.99,"az":0.04,"gx":12.1,"gy":73.4,"gz":4.2}
```

### Swing

Sent immediately when angular velocity crosses the swing threshold.

```json
{"type":"swing","seq":13,"ms":3470,"gyro":312.5,"accel":1.15,"jerk":1.8,"power":0.76}
```

### Config

Sent by the Windows app to update firmware thresholds at runtime.

```json
{"type":"config","swing":230.0,"cooldown":320}
```

### Config Ack

Sent by AtomS3R after applying a config packet.

```json
{"type":"config_ack","seq":15,"ms":3600,"gyro":0.0,"accel":1.0,"jerk":0.0,"power":0.0,"ax":0.0,"ay":0.0,"az":1.0,"gx":0.0,"gy":0.0,"gz":0.0}
```

## Fields

- `seq`: Monotonic packet sequence number from the AtomS3R.
- `ms`: AtomS3R uptime in milliseconds.
- `gyro`: Magnitude of angular velocity in degrees per second.
- `accel`: Magnitude of acceleration in g.
- `jerk`: Change in acceleration magnitude per second.
- `power`: Normalized event intensity from `0.0` to `1.0`.
- `swing`: Swing angular velocity threshold in degrees per second.
- `cooldown`: Minimum event repeat interval in milliseconds. Firmware also waits for the signal to fall below its release threshold before re-arming.
