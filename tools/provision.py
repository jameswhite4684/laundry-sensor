#!/usr/bin/env python3
"""Mint a device token so a unit counts as genuine hardware.

    python3 provision.py --mac A4:C1:38:2B:7F:90

Prints the token to store on the device. See src/security/provision.h for what this does
and, importantly, what it does not do -- the factory secret has to live inside
the firmware to be verified, so one flash dump from one genuine unit recovers it.
This raises the cost of casual cloning; it is not a wall.

Keep the secret out of git. tools/check_no_secrets.sh checks for that.
"""
import argparse, hashlib, hmac, os, re, sys

def token_for(mac: str, secret: bytes) -> str:
    clean = re.sub(r'[^0-9a-fA-F]', '', mac)
    if len(clean) != 12:
        sys.exit(f"MAC must be 6 bytes, got {len(clean)//2} from {mac!r}")
    raw = bytes.fromhex(clean)
    return hmac.new(secret, raw, hashlib.sha256).hexdigest()[:16]

ap = argparse.ArgumentParser()
ap.add_argument("--mac", help="device MAC, any separators")
ap.add_argument("--batch", help="file of MACs, one per line")
ap.add_argument("--secret", default=os.environ.get("FACTORY_SECRET"),
                help="factory secret; defaults to $FACTORY_SECRET")
a = ap.parse_args()

if not a.secret:
    sys.exit("Set --secret or the FACTORY_SECRET environment variable.\n"
             "It must match FACTORY_SECRET in src/core/config.h exactly.")
if "CHANGE-ME" in a.secret:
    sys.exit("The factory secret is still the placeholder. Change it before "
             "provisioning anything.")

secret = a.secret.encode()

if a.batch:
    for line in open(a.batch):
        m = line.strip()
        if m and not m.startswith("#"):
            print(f"{m}\t{token_for(m, secret)}")
elif a.mac:
    tok = token_for(a.mac, secret)
    print()
    print(f"  MAC   : {a.mac}")
    print(f"  token : {tok}")
    print()
    print("  Store it on the device over the serial console during production,")
    print("  then keep a record of MAC -> token so you can identify your units.")
    print()
else:
    ap.error("give --mac or --batch")
