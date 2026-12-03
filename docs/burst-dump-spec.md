<<<<<<< HEAD
# Raw burst-dump endpoint — on-demand waveform capture

**Status:** ready to implement. First, lightweight step of the "Raw waveform
capture" item in `FUTURE.md` / `DATA.md`. Export-only diagnostic — does not touch
detection or the health pipeline.

## Goal
Capture a single raw 1024-sample vibration burst on demand and stream the
time-series samples out as CSV, so the raw waveform of a confirmed-fault cycle can
be banked as training data before the machine is repaired. The pipeline already
captures bursts and extracts features (`crest/kurtosis/high_band/centroid`) but
then discards the raw samples — `burstBuf` (main.cpp ~L578) is overwritten on the
next burst, and only the five derived numbers persist in `CycleRecord`. This adds
a way to get the raw signal out.

No persistent storage: a 1024-float burst is 4 KB and NVS is only 20 KB. This is a
live grab the operator runs by hand during a running load.

## Endpoint
- `GET /api/burst.csv`, behind `authOk()` like every other data route.
- Register in `start()` alongside the others. **Handler budget:** currently 13/14
  used — this fills the last slot (14/14). If a later route is added, bump
  `conf.httpd.max_uri_handlers` (a little RAM per slot).
- Only reachable in `POWER_MODE 0` (the LAN server doesn't run on battery — see
  the guard in main.cpp). Fine: a machine under fault diagnosis is on
  mains/USB on a bench anyway.

## Capture from the loop, not the handler
The httpd handler runs in its own FreeRTOS task, separate from `loop()`, which
owns the LIS3DH. `BurstCapture::capture()` reconfigures the FIFO
(CTRL_REG5 / FIFO_CTRL) and blocks ~0.76 s (1024 / 1344 Hz). Doing that in the
handler would (a) block the server socket task for ~0.76 s and (b) race the live
health burst and other I2C in `loop()`.

Use the existing **`testRequested_` pattern** (`hTest` + the service block in the
main loop, ~main.cpp L2988):
1. Handler sets a request flag (e.g. `burstDumpRequested_`) and waits on a result
   flag with a timeout (~3 s).
2. The main loop, at a safe point (not mid cycle-burst), sees the flag, captures
   one burst into a **dedicated dump buffer** (NOT the shared `burstBuf`), records
   `got`, sets `burstDumpReady_`.
3. Handler wakes, streams the buffer, clears the flags. On timeout, return 503.

This serializes sensor access through the loop — the same reason the author pushed
the test-notification send out of its handler.

> Simpler but riskier alternative (only with an explicit sensor mutex): capture
> directly in the handler into a `malloc`'d buffer. Without the mutex the FIFO
> reconfig can corrupt a concurrent live health burst. Prefer the loop pattern.

## Capture details
- **Bypass the live energy gates** (`windowRms >= threshold*2`, "louder than
  previous", `burstsThisCycle` cap). The operator decides when to run it.
- Samples are **magnitude** `sqrt(x^2 + y^2 + z^2)` in m/s^2 — exactly what
  `capture()` already produces and what the health features see. (A 3-axis dump
  would need a modified FIFO read and 3x the data; magnitude v1 reuses the
  existing path and stays consistent with the stored features. Record 3-axis as a
  possible later enhancement, don't build it now.)
- Buffer: 1024 floats = 4 KB. A single static dump buffer reused per call is fine
  (not secret, no zeroize needed).

## Output format (CSV, streamed)
Stream with `httpd_resp_send_chunk` like `/api/log.csv` (~1024 lines, ~10-15 KB).
Lead with a self-documenting header — a burst on a still machine is just noise
floor, so the dump must say what state the machine was in:
```
# drumwise burst dump
# device=<id> fw=<ver> epoch=<unix> state=<running|idle|...> rms=<live> threshold=<thr> sample_rate_hz=1344 n=<got>
index,magnitude_ms2
0,0.9834
1,1.0021
...
```
Factor the row/header formatting into a small testable function (as was done for
`applyHealthFeatures`) so a host test can feed a known buffer and assert the CSV.

## Operator use
Run it by hand two or three times during a running faulty load (e.g. the squeaky
dryer) and save each response. The header's `state=running` plus a non-trivial
`rms` confirm the machine was actually moving when the sample was taken.

## Test
`test/test_burst_dump.cpp`: feed a known sample array through the formatting
function, assert the header fields and the `index,magnitude` lines (including the
`n=<got>` short-capture case). Build C6 in battery and mode-0. No page-size guard
(streamed, no fixed buffer).

## Do not
- Do not persist bursts to NVS (too small) or auto-dump every cycle (flash wear,
  flood).
- Do not touch the live health burst path, `burstBuf`, or detection.
=======
# On-demand raw waveform dump

## Purpose

`GET /api/burst.csv` downloads one raw, high-rate LIS3DH burst for diagnosing a
fault before repair. It is an explicit operator action, not cycle logging: the
dump is not saved to NVS, does not alter health records, and is never captured
automatically.

## Availability and authentication

- The route is available only in `POWER_MODE == 0`, when the LAN HTTPS server
  can remain online. It uses the server's existing Digest authentication via
  `authOk()`.
- The route is registered last, in handler slot 14 of the configured 14 slots.
- A concurrent or still-pending dump request receives `503 Service Unavailable`.
- A short or failed FIFO read returns an error; incomplete captures are not
  presented as a successful 1024-sample dump.

## Capture ownership and isolation

The HTTP handler only requests a dump, detaching the request using the server's
async-request API. The main loop performs the blocking, approximately
0.76-second FIFO read using `BurstCapture`, before continuing ordinary sampling,
then queues the CSV response back to the HTTP server task. The server task
remains available during acquisition, and the capture is serialized against
the live health burst, which also runs only from the main loop.

The dump has its own 1024-float buffer. It never writes to `burstBuf` or
`burstScratch`, and it does not depend on the health monitor's energy threshold,
burst count, or best-burst selection. Samples are the magnitude values produced
by `BurstCapture::capture()` in m/s². The capture restores the LIS3DH's prior
data rate before normal sampling resumes.

## CSV format

The first line is metadata:

```text
# device=<device-id>,fw=<firmware-version>,state=<state>,rms=<live-rms>,threshold=<live-threshold>,n=1024
```

The next line names the columns. Each subsequent row contains the zero-based
sample index and magnitude in m/s²:

```text
index,magnitude_m_s2
0,0.123456
...
```

The state, RMS, and threshold are snapshotted by the main loop when it begins
the requested capture. The response is streamed in bounded chunks and is named
`burst-<device-id>.csv`.

## Verification

`test/test_burst_dump.cpp` covers the metadata/column header, sample formatting,
and bounded-buffer failures. The full host test runner also links the firmware
headers, ensuring the authenticated route and main-loop service compile.
>>>>>>> 2fcbbe8910e4b67dfd09b22d3f800419c1659bbc
