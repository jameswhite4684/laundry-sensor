# drumwise Laundry Sensor — reaching it on your own network

Once the sensor has joined your WiFi you can open it in a browser to download its
history or install firmware, without going back to the setup access point.

```
https://<the sensor's IP address>/
```

Username `admin`, password the one printed on the device label — the same one you
used to join the setup network.

---

## Why your browser warns you, and what to do about it

The first time you open that address your browser will say the connection is not
private. **That is expected, and here is exactly why.**

Certificates are issued by public authorities to public names — `example.com`.
Your sensor lives at something like `192.168.1.42`, a private address that means a
different machine in every house on earth. No authority can issue a certificate
for it, because no authority can verify who owns it. Every local device with a web
page has this problem: your router, your printer, your NAS.

Some products work around it by routing everything through the manufacturer's
servers. That is precisely what killed SmartDry, and this product will not do it.

So the sensor signs its own certificate. The connection **is** encrypted. What the
browser is telling you is that it cannot independently confirm who is on the other
end — and you can, by checking the fingerprint.

### The one-time check

The setup page shows a fingerprint under **Security fingerprint**. It looks like:

```
3A:7F:19:C2:5E:0B:...
```

Read it there first, over the setup network — that connection is password
protected, which is what makes it a trustworthy place to learn the value.

When the browser warning appears, view the certificate details and compare. If it
matches, choose to continue and let the browser remember it.

### Then it should never happen again

**You should only ever see that warning once per browser.**

The sensor's certificate is generated once, on its first power-up, and is never
replaced. So if the warning comes back later on a device where you already
accepted it, that is a real signal — either something else is answering in place
of your sensor, or the sensor was factory reset.

This is why the certificate is **not** renewed automatically, and it is worth
being explicit because auto-renewal sounds like the more secure option. If the
sensor issued itself a new certificate every few months, you would get that same
warning on a schedule, and you would learn to dismiss it without looking. An
attacker's certificate would then be indistinguishable from a routine renewal. A
warning that appears regularly carries no information; a warning that should never
appear carries a lot.

### If the fingerprint does not match

Stop. Do not continue, and do not enter the password. Get in touch.

The only innocent explanation is a factory reset, which deliberately generates a
new certificate — a sensor changing hands should not inherit the previous owner's
trust.

---

## Notes for a laundromat or any site you do not control

`tools/fleet_collect.py` does the same verification without a browser, and there
it can be strict, because a script can pin a fingerprint and simply refuse:

```bash
python3 tools/fleet_collect.py \
    --http 10.0.0.21 10.0.0.22 10.0.0.23 \
    --device-password <label password> \
    --pins site-fingerprints.txt \
    --out site-data.csv
```

`site-fingerprints.txt` is one `ip fingerprint` line per unit, collected at
install time:

```
10.0.0.21  3A:7F:19:C2:5E:0B:...
10.0.0.22  91:04:BB:7D:2C:88:...
```

**The fingerprint is checked before any credentials are sent.** Authenticating
first and verifying afterwards would hand the digest exchange to whoever answered.
On mismatch the tool aborts rather than warning, because a script has no reason to
offer a "continue anyway" button.

Run without `--pins` and connections are encrypted but the peer is unverified. On
a home network that is a reasonable trade. On a laundromat's shared network it is
a real gap.

---

## Which link is protected by what

| Link | Encryption | Authentication |
|---|---|---|
| Setup access point | WPA2, per-device password | Password on the label |
| Sensor on your LAN | TLS, self-signed | Fingerprint, checked once by you |
| Fleet tooling | TLS, self-signed | Fingerprint pinned in a file |
| Notifications out | HTTPS to ntfy | See `SECURITY.md` |

The setup page is deliberately **not** TLS. Two reasons: WPA2 already encrypts
that link, and captive-portal detection requires plain HTTP — phones probe an
`http://` URL to decide whether to pop the page up, so a TLS-only listener would
mean the setup page never appears at all.

---

## Why the login is Digest and not the usual box

Ordinary HTTP Basic auth sends your password as base64, which is an encoding, not
encryption — anyone watching the network reads it. Digest never transmits the
password at all; it sends a one-way response to a challenge.

With TLS in place that may look redundant. It is not, for one specific moment: on
your very first connection, before you have checked the fingerprint, you do not
yet know who you are talking to. Digest means that even in that window, an
impostor never receives the password — the same password that protects the setup
network and therefore the device itself.

Belt and braces, for the one moment the other layer is weakest.
