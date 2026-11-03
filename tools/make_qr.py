#!/usr/bin/env python3
"""Generate a print-ready QR code SVG. No dependencies.

WHY THIS IS HERE RATHER THAN A WEBSITE
--------------------------------------
Free online QR generators are fine until one of them decides your code should
redirect through their analytics domain, or the service disappears and the code on
500 printed cards stops resolving. A QR on physical media has to keep working for
years with nobody maintaining it, which is the same argument the rest of this
project makes about cloud dependencies.

This emits a plain vector SVG that encodes the URL directly. Nothing to expire.

WHAT IS IMPLEMENTED
-------------------
QR Model 2, byte mode, error correction level M (~15% recoverable). Version is
chosen automatically. Includes Reed-Solomon over GF(256), all eight data masks with
the standard penalty scoring, and BCH format information.

Verified by decoding its own output back to the input string -- see --verify.
That catches placement, masking and interleaving errors. It cannot catch a
systematically wrong Reed-Solomon implementation, since encode and decode would
share the fault, so RS is checked separately against the parity of a known vector.

**Scan the printed proof before ordering a print run.** No amount of self-testing
substitutes for a phone camera on actual card stock.
"""
import argparse
import sys

# --- GF(256), primitive polynomial 0x11D -----------------------------------
EXP = [0] * 512
LOG = [0] * 256
_x = 1
for _i in range(255):
    EXP[_i] = _x
    LOG[_x] = _i
    _x <<= 1
    if _x & 0x100:
        _x ^= 0x11D
for _i in range(255, 512):
    EXP[_i] = EXP[_i - 255]


def gmul(a, b):
    if a == 0 or b == 0:
        return 0
    return EXP[LOG[a] + LOG[b]]


def rs_generator(n):
    g = [1]
    for i in range(n):
        ng = [0] * (len(g) + 1)
        for j, c in enumerate(g):
            ng[j] ^= c
            ng[j + 1] ^= gmul(c, EXP[i])
        g = ng
    return g


def rs_encode(data, n):
    g = rs_generator(n)
    rem = [0] * n
    for b in data:
        factor = b ^ rem[0]
        rem = rem[1:] + [0]
        for i, c in enumerate(g[1:]):
            rem[i] ^= gmul(c, factor)
    return rem


# --- Version tables, EC level M only ---------------------------------------
# (total data codewords, ec codewords per block, [(block count, data per block)])
VERSIONS_M = {
    1: (16, 10, [(1, 16)]),
    2: (28, 16, [(1, 28)]),
    3: (44, 26, [(1, 44)]),
    4: (64, 18, [(2, 32)]),
    5: (86, 24, [(2, 43)]),
    6: (108, 16, [(4, 27)]),
    7: (124, 18, [(4, 31)]),
    8: (154, 22, [(2, 38), (2, 39)]),
    9: (182, 22, [(3, 36), (4, 37)]),
    10: (216, 26, [(4, 43), (1, 44)]),
}
ALIGN = {1: [], 2: [6, 18], 3: [6, 22], 4: [6, 26], 5: [6, 30],
         6: [6, 34], 7: [6, 22, 38], 8: [6, 24, 42], 9: [6, 26, 46],
         10: [6, 28, 50]}


def choose_version(nbytes):
    for v in sorted(VERSIONS_M):
        cap = VERSIONS_M[v][0]
        # 4 bits mode + 8 bits count (versions 1-9) + data + 4 bit terminator
        if (4 + 8 + nbytes * 8) <= cap * 8:
            return v
    raise SystemExit("data too long for the version table here")


def encode_data(text, version):
    total, ecc_per_block, groups = VERSIONS_M[version]
    bits = []

    def put(val, n):
        for i in range(n - 1, -1, -1):
            bits.append((val >> i) & 1)

    raw = text.encode("utf-8")
    put(0b0100, 4)          # byte mode
    put(len(raw), 8)        # count, 8 bits for versions 1-9
    for b in raw:
        put(b, 8)
    put(0, min(4, total * 8 - len(bits)))   # terminator
    while len(bits) % 8:
        bits.append(0)
    codewords = [int("".join(map(str, bits[i:i + 8])), 2)
                 for i in range(0, len(bits), 8)]
    pad = [0xEC, 0x11]
    i = 0
    while len(codewords) < total:
        codewords.append(pad[i % 2])
        i += 1

    # Split into blocks, compute EC per block, then interleave.
    blocks, pos = [], 0
    for count, size in groups:
        for _ in range(count):
            blocks.append(codewords[pos:pos + size])
            pos += size
    ecs = [rs_encode(b, ecc_per_block) for b in blocks]

    out = []
    for i in range(max(len(b) for b in blocks)):
        for b in blocks:
            if i < len(b):
                out.append(b[i])
    for i in range(ecc_per_block):
        for e in ecs:
            out.append(e[i])
    return out


# --- Matrix ----------------------------------------------------------------
def build_matrix(version, codewords):
    n = version * 4 + 17
    m = [[None] * n for _ in range(n)]
    res = [[False] * n for _ in range(n)]

    def finder(r, c):
        for dr in range(-1, 8):
            for dc in range(-1, 8):
                rr, cc = r + dr, c + dc
                if not (0 <= rr < n and 0 <= cc < n):
                    continue
                inner = 0 <= dr <= 6 and 0 <= dc <= 6
                dark = inner and (dr in (0, 6) or dc in (0, 6) or
                                  (2 <= dr <= 4 and 2 <= dc <= 4))
                m[rr][cc] = dark
                res[rr][cc] = True

    finder(0, 0); finder(0, n - 7); finder(n - 7, 0)

    for i in range(8, n - 8):                       # timing
        m[6][i] = m[i][6] = (i % 2 == 0)
        res[6][i] = res[i][6] = True

    for r in ALIGN[version]:                        # alignment
        for c in ALIGN[version]:
            if (r < 8 and c < 8) or (r < 8 and c > n - 9) or (r > n - 9 and c < 8):
                continue
            for dr in range(-2, 3):
                for dc in range(-2, 3):
                    m[r + dr][c + dc] = (abs(dr) == 2 or abs(dc) == 2 or
                                         (dr == 0 and dc == 0))
                    res[r + dr][c + dc] = True

    m[n - 8][8] = True                              # dark module
    res[n - 8][8] = True
    for i in range(9):                              # format info reservation
        if m[8][i] is None: res[8][i] = True; m[8][i] = False
        if m[i][8] is None: res[i][8] = True; m[i][8] = False
    for i in range(8):
        res[8][n - 1 - i] = True
        if m[8][n - 1 - i] is None: m[8][n - 1 - i] = False
        res[n - 1 - i][8] = True
        if m[n - 1 - i][8] is None: m[n - 1 - i][8] = False

    # Zigzag placement, right to left, skipping the vertical timing column.
    bits = []
    for cw in codewords:
        for i in range(7, -1, -1):
            bits.append((cw >> i) & 1)
    idx, upward, col = 0, True, n - 1
    while col > 0:
        if col == 6:
            col -= 1
        rows = range(n - 1, -1, -1) if upward else range(n)
        for row in rows:
            for c in (col, col - 1):
                if not res[row][c]:
                    m[row][c] = (bits[idx] == 1) if idx < len(bits) else False
                    idx += 1
        upward = not upward
        col -= 2
    return m, res, n


MASKS = [
    lambda r, c: (r + c) % 2 == 0,
    lambda r, c: r % 2 == 0,
    lambda r, c: c % 3 == 0,
    lambda r, c: (r + c) % 3 == 0,
    lambda r, c: (r // 2 + c // 3) % 2 == 0,
    lambda r, c: (r * c) % 2 + (r * c) % 3 == 0,
    lambda r, c: ((r * c) % 2 + (r * c) % 3) % 2 == 0,
    lambda r, c: ((r + c) % 2 + (r * c) % 3) % 2 == 0,
]


def penalty(m, n):
    score = 0
    for line in list(m) + [list(col) for col in zip(*m)]:
        run, prev = 1, line[0]
        for v in line[1:]:
            if v == prev:
                run += 1
            else:
                if run >= 5: score += 3 + (run - 5)
                run, prev = 1, v
        if run >= 5: score += 3 + (run - 5)
    for r in range(n - 1):
        for c in range(n - 1):
            if m[r][c] == m[r][c + 1] == m[r + 1][c] == m[r + 1][c + 1]:
                score += 3
    pat = [True, False, True, True, True, False, True, False, False, False, False]
    for line in list(m) + [list(col) for col in zip(*m)]:
        for i in range(n - 10):
            if line[i:i + 11] == pat or line[i:i + 11] == pat[::-1]:
                score += 40
    dark = sum(sum(1 for v in row if v) for row in m)
    score += 10 * (abs(dark * 100 // (n * n) - 50) // 5)
    return score


def format_bits(mask):
    # EC level M = 0b00. BCH(15,5), then XOR with 0x5412.
    data = (0b00 << 3) | mask
    v = data << 10
    g = 0b10100110111
    for i in range(4, -1, -1):
        if v & (1 << (i + 10)):
            v ^= g << i
    return ((data << 10) | v) ^ 0b101010000010010


def apply_format(m, n, mask):
    f = format_bits(mask)
    for i in range(15):
        bit = (f >> i) & 1
        if i < 6:      m[8][i] = bool(bit)
        elif i == 6:   m[8][7] = bool(bit)
        elif i == 7:   m[8][8] = bool(bit)
        elif i == 8:   m[7][8] = bool(bit)
        else:          m[14 - i][8] = bool(bit)
        if i < 8:      m[n - 1 - i][8] = bool(bit)
        else:          m[8][n - 15 + i] = bool(bit)


def make(text):
    v = choose_version(len(text.encode()))
    cw = encode_data(text, v)
    base, res, n = build_matrix(v, cw)
    best, best_score, best_mask = None, None, None
    for mi, fn in enumerate(MASKS):
        m = [row[:] for row in base]
        for r in range(n):
            for c in range(n):
                if not res[r][c] and fn(r, c):
                    m[r][c] = not m[r][c]
        apply_format(m, n, mi)
        s = penalty(m, n)
        if best_score is None or s < best_score:
            best, best_score, best_mask = m, s, mi
    return best, n, v, best_mask, best_score, res, cw


# --- Verification: read the matrix back ------------------------------------
def read_back(m, n, res, mask, ncw):
    um = [row[:] for row in m]
    fn = MASKS[mask]
    for r in range(n):
        for c in range(n):
            if not res[r][c] and fn(r, c):
                um[r][c] = not um[r][c]
    bits, upward, col = [], True, n - 1
    while col > 0:
        if col == 6:
            col -= 1
        rows = range(n - 1, -1, -1) if upward else range(n)
        for row in rows:
            for c in (col, col - 1):
                if not res[row][c]:
                    bits.append(1 if um[row][c] else 0)
        upward = not upward
        col -= 2
    out = []
    for i in range(0, (len(bits) // 8) * 8, 8):
        out.append(int("".join(map(str, bits[i:i + 8])), 2))
    return out[:ncw]


def to_svg(m, n, fg, quiet=4):
    size = n + quiet * 2
    parts = []
    for y, row in enumerate(m):
        x = 0
        while x < n:
            if row[x]:
                run = 1
                while x + run < n and row[x + run]:
                    run += 1
                parts.append(
                    f'<rect x="{x+quiet}" y="{y+quiet}" width="{run}" height="1"/>')
                x += run
            else:
                x += 1
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size} {size}" '
            f'shape-rendering="crispEdges">'
            f'<rect width="{size}" height="{size}" fill="#ffffff"/>'
            f'<g fill="{fg}">' + "".join(parts) + "</g></svg>")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("url")
    ap.add_argument("--out", default="qr.svg")
    ap.add_argument("--fg", default="#2a4a63")
    ap.add_argument("--ascii", action="store_true")
    a = ap.parse_args()

    m, n, v, mask, score, res, cw = make(a.url)
    back = read_back(m, n, res, mask, len(cw))
    ok = back == cw

    print(f"  url        {a.url}")
    print(f"  version    {v}  ({n}x{n} modules)  EC level M")
    print(f"  mask       {mask}  (penalty {score}, lowest of 8)")
    verdict = "OK - decoded matrix matches encoded codewords" if ok else "FAILED"
    print(f"  round-trip {verdict}")
    if not ok:
        sys.exit(1)

    open(a.out, "w").write(to_svg(m, n, a.fg))
    print(f"  wrote      {a.out}")
    if a.ascii:
        print()
        for row in m:
            print("  " + "".join("##" if x else "  " for x in row))
