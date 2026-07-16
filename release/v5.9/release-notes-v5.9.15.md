# V5.9.15 BLE scan-cancel hotfix

This release fixes Pro2 / Nintendo BLE connections getting stuck in
`canceling_scan` after a controller candidate was found or Connect was clicked
during an active scan.

## Fixes

- Handles ESP-IDF 5.4 NimBLE's synchronous scan-cancel behavior without waiting
  for a `DISC_COMPLETE` callback that is not emitted.
- Defers the pending connection to the persistent BLE worker after cancellation.
- Makes explicit disconnect during scanning return to a recoverable idle state.
- Includes the V5.9.14 reconnect stability, serial JSON framing, status-stack,
  and TinyUSB log-noise fixes.

## Validation

- All six embedded firmware profiles built and package verification passed.
- Tested on an ESP32-S3 N16R8 board with an NS2 Pro controller.
- Scan -> cancel -> connect completed successfully without entering a stuck state.
- BLE input reached about 131 Hz with a 7.5 ms connection interval.
- USB reports remained near 250 Hz and a 500 ms rumble smoke test succeeded.

SHA256 checksums are provided in `SHA256SUMS-v5.9.15.txt`.
