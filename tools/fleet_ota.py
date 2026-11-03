#!/usr/bin/env python3
"""Update a whole site of laundry sensors from one command.

    python3 fleet_ota.py firmware.bin --broker 10.0.0.5 --version 1.2.0

What it does:
  1. Serves firmware.bin over plain HTTP from this machine.
  2. Publishes one MQTT command telling every unit where to get it.
  3. Watches the units check in and reports which have taken the update.

Why plain HTTP is fine
----------------------
Because the image is SIGNED and the device verifies the signature before
installing it (see OTA.md), the transport does not need to be trusted. A unit
handed a tampered image rejects it. That is what lets this be a laptop on the
laundromat's own WiFi instead of a cloud service you have to operate forever.

Why this beats walking around with a USB cable
----------------------------------------------
The ESP32-C6 has no USB host controller, so a sensor cannot read a thumb drive --
that idea needs different silicon. USB flashing needs a laptop cable per unit.
At 60 machines that is an hour of crouching behind appliances; this is one
command and a coffee.

Requires:  pip install paho-mqtt
"""

import argparse
import hashlib
import http.server
import ipaddress
import json
import socket
import socketserver
import sys
import threading
import time

try:
    import paho.mqtt.client as mqtt
except ImportError:
    sys.exit("Needs paho-mqtt:  pip install paho-mqtt")


def local_ip_towards(host: str) -> str:
    """Find which of our addresses a device would reach us on.

    Picking the wrong interface is the most common way this fails: a laptop on
    both WiFi and a VPN will happily advertise a URL the sensors cannot route to,
    and the failure looks like the units ignoring the command.
    """
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect((host, 1))
        return s.getsockname()[0]
    finally:
        s.close()


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    served = 0

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        QuietHandler.served += 1
        print(f"  → {self.client_address[0]} is downloading "
              f"({QuietHandler.served} so far)")
        return super().do_GET()


def serve_dir(directory: str, port: int):
    class Handler(QuietHandler):
        def __init__(self, *a, **kw):
            super().__init__(*a, directory=directory, **kw)

    socketserver.TCPServer.allow_reuse_address = True
    httpd = socketserver.TCPServer(("", port), Handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("firmware", help="path to firmware.bin (signed)")
    ap.add_argument("--broker", required=True, help="MQTT broker address")
    ap.add_argument("--port", type=int, default=1883)
    ap.add_argument("--user")
    ap.add_argument("--password")
    ap.add_argument("--version", required=True,
                    help="version string; units skip an update they already ran")
    ap.add_argument("--http-port", type=int, default=8000)
    ap.add_argument("--target", default="all",
                    help="'all' for the whole site, or a device id like a4b3c2")
    ap.add_argument("--watch", type=int, default=900,
                    help="seconds to watch for check-ins (default 900)")
    ap.add_argument("--no-retain", action="store_true",
                    help="do not retain; only units awake right now will update")
    args = ap.parse_args()

    import os
    path = os.path.abspath(args.firmware)
    if not os.path.isfile(path):
        sys.exit(f"no such file: {path}")

    data = open(path, "rb").read()
    md5 = hashlib.md5(data).hexdigest()
    size_kb = len(data) / 1024

    # An unsigned image will be rejected by every device, so it is much kinder to
    # notice here than after publishing to 60 machines. Espressif appends a
    # signature block to the end of a signed binary, which makes the file larger
    # than a whole number of 4 KB flash pages; unsigned builds are page-aligned.
    looks_signed = len(data) % 4096 != 0
    if not looks_signed:
        print("  ! WARNING: this image looks UNSIGNED (size is 4 KB aligned).")
        print("  ! With signed-app verification enabled, every unit will reject")
        print("  ! it. See OTA.md for the espsecure.py signing step.")
        if input("  ! Continue anyway? [y/N] ").strip().lower() != "y":
            sys.exit(1)

    my_ip = local_ip_towards(args.broker)
    try:
        ipaddress.ip_address(my_ip)
    except ValueError:
        sys.exit(f"could not determine a routable local address (got {my_ip})")

    url = f"http://{my_ip}:{args.http_port}/{os.path.basename(path)}"
    topic = ("laundry/all/ota" if args.target == "all"
             else f"laundry/{args.target}/ota")
    payload = json.dumps({"url": url, "md5": md5, "version": args.version})

    print()
    print(f"  firmware : {os.path.basename(path)}  ({size_kb:.0f} KB)")
    print(f"  md5      : {md5}")
    print(f"  signed   : {'looks signed' if looks_signed else 'NO'}")
    print(f"  serving  : {url}")
    print(f"  topic    : {topic}  ({'retained' if not args.no_retain else 'live only'})")
    print()

    httpd = serve_dir(os.path.dirname(path), args.http_port)

    checked_in = {}

    def on_message(_c, _u, msg):
        parts = msg.topic.split("/")
        if len(parts) >= 3 and parts[2] == "status":
            dev = parts[1]
            if dev not in checked_in:
                checked_in[dev] = time.time()
                print(f"  ✓ {dev} checked in ({len(checked_in)} units seen)")

    client = mqtt.Client()
    if args.user:
        client.username_pw_set(args.user, args.password or "")
    client.on_message = on_message
    client.connect(args.broker, args.port, 60)
    client.subscribe("laundry/+/status")
    client.loop_start()

    client.publish(topic, payload, qos=1, retain=not args.no_retain)
    print("  command published.")
    print()
    print("  Battery units act on this at their next wake, so expect a few")
    print("  hours for a full site rather than a few minutes. Units below 40%")
    print("  charge will refuse and pick it up after their next charge.")
    print()
    print(f"  Watching for {args.watch}s. Ctrl-C to stop (units still update).")
    print()

    try:
        deadline = time.time() + args.watch
        while time.time() < deadline:
            time.sleep(2)
    except KeyboardInterrupt:
        pass

    print()
    print(f"  downloads served : {QuietHandler.served}")
    print(f"  units checked in : {len(checked_in)}")
    if not args.no_retain:
        print()
        print("  The command is RETAINED, so units that were asleep or flat will")
        print("  still take it whenever they next connect. To stop that, clear it:")
        print(f"    mosquitto_pub -h {args.broker} -t {topic} -r -n")

    client.loop_stop()
    httpd.shutdown()


if __name__ == "__main__":
    main()
