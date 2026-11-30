#!/usr/bin/env python3
"""Pull the cycle log off every sensor on a site and merge it into one CSV.

    python3 fleet_collect.py --broker 10.0.0.5 --out site-data.csv

Two sources, and it will use whichever is available:

  MQTT   Every unit publishes a record on laundry/<id>/record as each cycle
         finishes. If you own the broker (your laundromat pilot), subscribe and
         you get the data continuously with nobody visiting anything.

  HTTP   Each unit serves its whole history at laundry-<id>.csv from the setup
         portal. Needs the unit in maintenance mode, so this is the route for
         a customer's house rather than a site you control.

Why not a cloud endpoint the devices post to: SECURITY.md, and the fact that a
server you must keep running forever is the thing that killed SmartDry. The data
lives on the devices until you fetch it.

Requires:  pip install paho-mqtt
"""
import argparse, csv, json, os, sys, time
from datetime import datetime, timezone

FIELDS = ["device","seq","epoch","iso_time","uptime_s","duration_s","duration_min",
          "peak_rms","mean_rms","crest","kurtosis","high_band","centroid",
          "threshold","quiet_s","machine","batt_pct","source"]

def iso(epoch):
    if not epoch: return ""
    try: return datetime.fromtimestamp(int(epoch), timezone.utc).isoformat()
    except Exception: return ""

def from_mqtt(args):
    try:
        import paho.mqtt.client as mqtt
    except ImportError:
        sys.exit("Needs paho-mqtt:  pip install paho-mqtt")
    rows, seen = [], set()

    def on_msg(_c, _u, msg):
        parts = msg.topic.split("/")
        if len(parts) < 3 or parts[2] != "record": return
        dev = parts[1]
        try: d = json.loads(msg.payload.decode())
        except Exception: return
        key = (dev, d.get("seq"))
        if key in seen: return
        seen.add(key)
        dur = d.get("duration", 0)
        rows.append({
            "device": dev, "seq": d.get("seq"), "epoch": d.get("epoch", 0),
            "iso_time": iso(d.get("epoch", 0)), "uptime_s": d.get("uptime"),
            "duration_s": dur, "duration_min": round(dur / 60.0, 1),
            "peak_rms": d.get("peak"), "mean_rms": d.get("mean"),
            "crest": d.get("crest"), "kurtosis": d.get("kurtosis"),
            "high_band": d.get("high_band"), "centroid": d.get("centroid"),
            "threshold": d.get("threshold"), "quiet_s": d.get("quiet"),
            "machine": d.get("machine"), "batt_pct": d.get("batt"),
            "source": "mqtt"})
        print(f"  + {dev} cycle {d.get('seq')}  {dur/60:.0f} min")

    c = mqtt.Client()
    if args.user: c.username_pw_set(args.user, args.password or "")
    c.on_message = on_msg
    c.connect(args.broker, args.port, 60)
    # Retained records replay immediately; live ones arrive as cycles finish.
    c.subscribe("laundry/+/record")
    c.loop_start()
    print(f"  listening {args.watch}s on {args.broker} (Ctrl-C to stop early)")
    try:
        deadline = time.time() + args.watch
        while time.time() < deadline: time.sleep(1)
    except KeyboardInterrupt: pass
    c.loop_stop()
    return rows

def fmt_fp(s):
    """Normalise a fingerprint so a value retyped from the setup page compares
    equal to one computed here. Mirrors fingerprintsEqual() in src/security/webcert.h --
    people will not reproduce the punctuation, and rejecting them over a colon
    would teach them to skip the check entirely."""
    hexonly = "".join(c for c in s.upper() if c in "0123456789ABCDEF")
    return ":".join(hexonly[i:i+2] for i in range(0, len(hexonly), 2))


def fetch_one(host, password, pin, user="admin", timeout=30):
    """Fetch one unit's CSV over HTTPS with digest auth.

    Two things differ from a normal HTTPS client, both deliberate.

    Certificate verification is disabled and replaced with an explicit
    fingerprint check. The device signs its own certificate -- no public CA will
    issue for a LAN address -- so the standard chain check can only ever fail.
    Turning verification off and comparing the fingerprint ourselves is STRICTER
    than the default, not looser: a CA-signed certificate for the wrong device
    would pass a chain check and fail this one.

    Digest, not Basic. Basic would put the password on the wire in base64, and
    that same password protects the setup AP.
    """
    import hashlib, ssl, urllib.request

    ctx = ssl.create_default_context()
    ctx.check_hostname = False
    ctx.verify_mode = ssl.CERT_NONE

    if pin:
        # Pull the certificate first and compare before sending credentials.
        # Order matters: authenticating to an unverified peer hands the digest
        # exchange to whoever answered.
        pem = ssl.get_server_certificate((host, 443))
        raw = ssl.PEM_cert_to_DER_cert(pem)
        got = fmt_fp(hashlib.sha256(raw).hexdigest())
        want = fmt_fp(pin)
        if got != want:
            raise SystemExit(
                f"\n  !! FINGERPRINT MISMATCH for {host}\n"
                f"     expected {want}\n"
                f"     got      {got}\n"
                f"     Refusing to send credentials. Either this is not your\n"
                f"     device, or it was factory reset (which regenerates the\n"
                f"     certificate on purpose).\n")

    mgr = urllib.request.HTTPPasswordMgrWithDefaultRealm()
    mgr.add_password(None, f"https://{host}/", user, password)
    opener = urllib.request.build_opener(
        urllib.request.HTTPDigestAuthHandler(mgr),
        urllib.request.HTTPSHandler(context=ctx))
    with opener.open(f"https://{host}/api/log.csv", timeout=timeout) as r:
        return r.read().decode()


def from_http(hosts, password, pins):
    rows = []
    for h in hosts:
        try:
            text = fetch_one(h, password, pins.get(h))
        except Exception as e:
            print(f"  ! {h}: {e}")
            continue
        rd = list(csv.DictReader(text.splitlines()))
        for d in rd:
            dur = int(d.get("duration_s", 0) or 0)
            rows.append({
                "device": h, "seq": d.get("seq"), "epoch": d.get("epoch"),
                "iso_time": iso(d.get("epoch")), "uptime_s": d.get("uptime_s"),
                "duration_s": dur, "duration_min": round(dur/60.0, 1),
                "peak_rms": d.get("peak_rms"), "mean_rms": d.get("mean_rms"),
                "crest": d.get("crest"), "kurtosis": d.get("kurtosis"),
                "high_band": d.get("high_band"), "centroid": d.get("centroid"),
                "threshold": d.get("threshold"), "quiet_s": d.get("quiet_s"),
                "machine": d.get("machine"), "batt_pct": d.get("batt_pct"),
                "source": "http"})
        print(f"  + {h}: {len(rd)} records")
    return rows

ap = argparse.ArgumentParser()
ap.add_argument("--broker"); ap.add_argument("--port", type=int, default=1883)
ap.add_argument("--user"); ap.add_argument("--password")
ap.add_argument("--watch", type=int, default=60, help="seconds to listen on MQTT")
ap.add_argument("--http", nargs="*", default=[], help="unit IPs to fetch CSV from")
ap.add_argument("--device-password", help="per-device password from the label")
ap.add_argument("--pins", help="file of 'ip fingerprint' lines, one per unit")
ap.add_argument("--out", default="site-data.csv")
a = ap.parse_args()
if not a.broker and not a.http: ap.error("give --broker and/or --http")
if a.http and not a.device_password:
    ap.error("--http needs --device-password (printed on the device label)")

# Fingerprints are optional but strongly recommended for a site you do not
# control. Without them the connection is encrypted but the peer is unverified,
# which on a laundromat's shared network is a real gap rather than a theoretical
# one. Format: one "10.0.0.21 AA:BB:CC:..." line per unit.
pins = {}
if a.pins:
    with open(a.pins) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"): continue
            parts = line.split()
            if len(parts) >= 2: pins[parts[0]] = parts[1]
elif a.http:
    print("  (no --pins given: connections are encrypted but peers unverified)")

print()
rows = []
if a.broker: rows += from_mqtt(a)
if a.http:   rows += from_http(a.http, a.device_password, pins)

# Merge with anything collected before, keyed on device+seq so repeated runs
# accumulate rather than overwrite. This file is the asset; never clobber it.
existing = []
if os.path.exists(a.out):
    with open(a.out) as f: existing = list(csv.DictReader(f))
    print(f"\n  merging with {len(existing)} existing rows in {a.out}")
merged = {(r["device"], str(r["seq"])): r for r in existing}
added = 0
for r in rows:
    k = (r["device"], str(r["seq"]))
    if k not in merged: added += 1
    merged[k] = r

out = sorted(merged.values(), key=lambda r: (r["device"], int(r["seq"] or 0)))
with open(a.out, "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=FIELDS); w.writeheader(); w.writerows(out)

devs = sorted({r["device"] for r in out})
print(f"\n  {len(out)} total records from {len(devs)} devices ({added} new)")
for d in devs:
    n = sum(1 for r in out if r["device"] == d)
    print(f"    {d}: {n}")
print(f"\n  wrote {a.out}")
print("  Back this up. HEALTH.md and BUSINESS.md both argue this dataset is the")
print("  asset a clone cannot copy.\n")
