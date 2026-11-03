# Money spent

Actual invoices, not estimates. Phase 0 is two units plus the consumables that
will carry through Phase 1.

---

## Totals

| Order | Date | Total |
|---|---|---|
| Adafruit #3723947-7301817252 | 8 Aug 2026 | **$103.69** |
| Amazon #113-9541896-8718602 | 8 Aug 2026 | **$43.63** |
| `drumwiselaundry.com`, first year | 9 Aug 2026 | **$12.99** |
| | | **$160.31** |

### On that domain purchase

$12.99 rather than $49.99, and the difference is worth recording as a pattern.

The registrar offered the .com for **$0.01 for the first year — on a mandatory
three-year term at $24.99/year**, so roughly $50 committed upfront against a market
rate nearer $11. The penny was the hook; the lock-in was how they recovered it.

It also would have bought three years of the *wrong* name — a clearance search
turned up a live Class 42 registration hours later and the candidate was dropped.
Support swapped the domain rather than honouring a dead three-year term, which only
worked because the term had not started running.

Two things to take from it: **check any "first year free" offer against the renewal
term before committing**, and **buy one year of anything whose name you have not
finished clearing.**

---

## Adafruit — $103.69

| Qty | PID | Item | Unit | Total |
|---|---|---|---|---|
| 2 | 5933 | ESP32-C6 Feather - STEMMA QT | $14.95 | $29.90 |
| 2 | 2809 | LIS3DH triple-axis accelerometer | $4.95 | $9.90 |
| 2 | 2011 | Lithium ion battery 2000 mAh | $12.50 | $25.00 |
| 2 | 4210 | STEMMA QT cable 100 mm | $0.95 | $1.90 |
| 1 | 4993 | Silicone USB-C dust covers, 10 pack | $1.50 | $1.50 |
| 1 | 3299 | Black nylon M2.5 screw and standoff set | $16.95 | $16.95 |
| | | Subtotal | | $85.15 |
| | | UPS Ground | | $18.54 |
| | | Tax | | $0.00 |
| | | **Total** | | **$103.69** |

**Shipping is 22% of this order.** Worth remembering before splitting future
purchases across two Adafruit orders — a second $18.54 buys most of a third
Feather.

## Amazon — $43.63

| Item | Cost |
|---|---|
| LOVIMAG neodymium bars 60 × 10 × 3 mm, 24 pack | $16.99 |
| LeMotech ABS project box, 5 pack | $10.99 |
| Navona VHB 5952 foam tape, 32 pieces | $6.99 |
| Gorilla 2-part epoxy, 5 minute, 0.85 oz | $5.97 |
| Subtotal | $40.94 |
| Shipping | $6.99 |
| Free shipping credit | −$6.99 |
| Promotion | −$0.55 |
| Tax | $3.24 |
| **Total** | **$43.63** |

---

## The number that actually matters

Splitting parts consumed by each unit from stock that serves many:

**Per unit — $33.35**

```
Feather 5933         $14.95
LIS3DH 2809          $ 4.95
LiPo 2011 2000 mAh   $12.50
STEMMA cable 4210    $ 0.95
```

**One-time stock — $59.39**, enough for roughly five more units:

```
Standoff kit 3299    $16.95   240 pieces
Magnets, 24 pack     $16.99   4 per unit -> 6 units
Boxes, 5 pack        $10.99   5 units
VHB tape, 32 pack    $ 6.99   many
Epoxy                $ 5.97   many
Dust covers, 10 pack $ 1.50   10 units
```

### Shipping is what actually sets the marginal cost

The obvious arithmetic says unit 3 costs $33.35 of parts plus about $5.60 of
drawn-down stock, so roughly **$39**. That figure is wrong, and it is wrong in the
flattering direction, because a reorder of Adafruit parts carries **another
$18.54 of UPS Ground**. Nothing in the parts list changes; the courier does not
care that it is a small order.

| Units ordered at once | Adafruit parts | Shipping | Stock drawn | Per unit |
|---|---|---|---|---|
| 1 | $33.35 | $18.54 | $5.60 | **$57.49** |
| 2 | $66.70 | $18.54 | $11.20 | $48.22 |
| 5 | $166.75 | $18.54 | $28.00 | **$42.66** |
| 10 | $333.50 | $18.54 | $56.00 | $40.80 |

So a one-off third unit costs **47% more** than a unit built as part of a batch of
five. Shipping was already 22% of the first Adafruit order; on a single-unit
reorder it is 36%.

Two consequences worth acting on:

- **Do not reorder one unit at a time.** Phase 1 in `ROADMAP.md` wants ten units on
  ten different machines. Ordering those in one go rather than as they are needed
  saves roughly $150 in courier fees alone.
- **Check the free-shipping threshold before splitting an order.** A larger single
  order may cross it, in which case the marginal cost falls further.

For comparison, units 1 and 2 cost $73.66 each with every consumable loaded onto
them — the honest figure for what has been spent, as distinct from what the next
unit costs.

### What this says about the business

None of these figures are COGS, and it would be a mistake to price against them.
At prototype quantity this is a dev-board bill of materials: two boards, a cable
and a charger that `ROADMAP.md` Phase 5 collapses onto a single PCB. The useful
comparison is not against a $20 ThirdReality sensor but against what that
consolidated board costs at a few hundred units — the only number a price can be
built on.

What the table above does say is smaller and more immediate: **logistics already
dominates at this scale.** Shipping is a third of a single-unit reorder while the
accelerometer is under 9% of it. Optimising the bill of materials before Phase 5
is optimising the wrong term.

The honest framing for now: **$160 bought the ability to find out whether the
detector works**, plus a name that survived a trademark search. That is the entire
return expected from this spend.

Worth keeping in proportion: the domain and the name clearance cost $12.99 and an
afternoon. Forming the LLC would cost $236 — more than the entire hardware spend —
and protects two prototypes on your own machines that cannot hurt anyone but you.
`BRAND.md` puts the trigger for both the entity and the trademark filing at the same
place: **before a unit goes on someone else's machine.**

---

## Not yet purchased

| Item | Why deferred |
|---|---|
| ThirdReality sensor | Zigbee, and this household is Google Home. Needs a coordinator and a broker to be useful — a Phase 1 exercise, not a Phase 0 blocker. See `FUTURE.md` |
| Zigbee coordinator | Same |
| 6600 mAh cell (PID 353, ~$29) | Commercial pilot only. `PARTS.md` has the runtime table |
