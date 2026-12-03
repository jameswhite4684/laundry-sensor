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
