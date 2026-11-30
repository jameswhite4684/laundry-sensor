# Brand and trademark clearance brief

The palette to hand to Design, and everything an attorney would ask for, so that
engagement is billed for judgement rather than for extracting facts you already
have.

**The trademark sections are a preparation checklist, not legal advice.** Nothing
here substitutes for a clearance opinion.

## Palette

Hand this section to Design. Declared in `tools/make_brand_assets.py` and generated
from there — **never sample a colour out of a PNG.**

Two brand colours are not a palette. A real one needs the text-safe variants, the
neutrals, and the states, or every new surface invents its own.

### Core

| Token | Hex | Use |
|---|---|---|
| `navy-900` | `#16283A` | Text on cyan. Dark-mode page background |
| **`navy-700`** | **`#284561`** | **Primary.** Logo tile, buttons, headings |
| `navy-500` | `#3D6285` | Hover state, secondary fills |
| `navy-100` | `#D6E0EA` | Borders and dividers on light |
| `navy-50` | `#EEF3F7` | Tinted panel backgrounds |

### Accent

| Token | Hex | Use |
|---|---|---|
| `cyan-700` | `#0B7A87` | **Accent text on white.** The only accent safe for small type |
| **`cyan-500`** | **`#00D2D3`** | **Brand accent. Graphics only** — logo, rules, icons |
| `cyan-200` | `#8FE9EA` | Accent text on dark backgrounds |
| `cyan-50` | `#E2FAFA` | Highlight fills |

### Neutral and state

| Token | Hex | Use |
|---|---|---|
| `ink` | `#1A1D21` | Body text |
| `muted` | `#5C6570` | Secondary text, captions |
| `line` | `#E3E7EB` | Hairlines |
| `paper` | `#FFFFFF` | Surfaces |
| `success` | `#0F6E56` | Already used in `portal_page.h` |
| `warning` | `#854F0B` | Already used in `portal_page.h` |
| `danger` | `#A32D2D` | Already used in `portal_page.h` |

The three state colours are taken from the shipping firmware rather than invented,
so the website and the device UI agree without anyone reconciling them later.

### The two rules that matter

Both come from the same fact: **`cyan-500` is far too light to carry text.**

> **1. Never set type in `cyan-500`.** On white it is 1.9:1 against a 4.5:1
> requirement — it looks washed on screen and washes out further in print, where
> saturated cyans shift. Use `cyan-700` on light, `cyan-200` on dark.
>
> **2. A cyan button needs `navy-900` text, not white.** White on `cyan-500` is
> 1.9:1. Navy-900 on it is 8.0:1.

### The primary button

Superseding earlier advice here, which said to make primary buttons navy and keep
cyan for accents. That was wrong in practice, for a reason contrast ratios alone do
not surface.

**A navy button sits below a navy header band, and the two are the same colour** —
1.0:1 between them. The label was perfectly legible at 9.9:1; the button simply did
not read as a button. It looked like a second header. Cyan against the band is
5.3:1 and unmistakably a control.

```
background   cyan-500   #00D2D3      label  navy-900  8.0:1
border       cyan-700   #0B7A87      1px, and it is load-bearing
hover        #00B3B4                 label  5.8:1
focus ring   navy-700   #284561      3px, offset 2px, 8.9:1 on the page
```

**The border is not decoration.** Cyan fill against the page is 1.7:1, which fails
WCAG 1.4.11 for non-text UI boundaries — without it the button has no visible edge
and dissolves into the background. `cyan-700` gives that edge 4.5:1.

**Hover darkens, it does not lighten.** The instinct is to brighten on hover, but
the label is dark: lightening the fill washes it out at the exact moment the
pointer is on it. 8.0:1 at rest, 5.8:1 hovered, both clear of 4.5.

This is also the one place `cyan-500` genuinely earns its keep. Every other use —
text on white, a white label on cyan — failed. A filled control with a dark label
is what a colour that light is actually good for.

### Verified pairings

| Pair | Ratio | |
|---|---|---|
| White on `navy-700` — buttons | 9.9:1 | ok |
| `cyan-500` on `navy-700` — the logo | 5.3:1 | ok |
| `navy-700` on `cyan-500` — inverse logo | 5.3:1 | ok |
| `navy-900` on `cyan-500` — button label | 8.0:1 | ok |
| `cyan-700` on white — accent text | 5.1:1 | ok |
| `cyan-200` on `navy-700` — dark UI text | 7.1:1 | ok |
| `ink` on white | 16.9:1 | ok |
| `muted` on white | 5.9:1 | ok |
| **White on `cyan-500`** | **1.9:1** | **never** |
| **`cyan-500` on white** | **1.9:1** | **never** |

### Variants generated

`tools/make_brand_assets.py` emits four SVGs from the palette above: icon and
lockup, each in a light and a dark form. The dark variants invert the tile -- cyan
tile, navy glyph -- because a navy tile on a navy page disappears.

`tools/make_logo_png.py` then rasterises both lockups to transparent PNGs for
slides and dark UI. The SVGs were always transparent; the PNGs were not, because
LibreOffice flattens onto white unless told otherwise and does not mention it.

Change a hex there and re-run; nothing is hand-edited or sampled from a PNG.

### Everything is outlined — and here is what it cost to learn that

Both the icon's "d" and the lockup's wordmark are paths. Neither is `<text>`.

The "d" was outlined first, for `src/web/logo.h`: the setup access point has no
internet, so there is no webfont to fetch, and the device would otherwise render
the brand mark in a fallback face — subtly wrong, on every unit, permanently.

**The lockup's wordmark was left as live text, and that shipped a broken logo.**
The tile's right edge has to land in a band **0.0438 em wide** between the "m"
and the "w" — the only band where cyan still sits on navy and ink does not touch
the tile. No font substitution survives a tolerance that small. `docs/figures/logo.png`
was rasterised on a machine without Archivo, the fallback set "drum" wider than
the tile it was drawn for, and the "m" collided with the "w" by 3.4% of the tile
width. It went out in all three build guides and nobody spotted it for a week,
because a logo looks like a logo at thumbnail size.

Two things prevent a recurrence. `tools/outline_glyph.py --wordmark` regenerates
the outlines from the Archivo subset committed at `brand/font/`, and **refuses**
if that font's advances do not match the geometry the lockup was laid out
against. `tools/check_logo.py` then asserts the rendered result: no accent ink
outside the tile, a positive clear band between the runs, and no `<text>` element
anywhere in the lockup.

Run `check_logo.py` before shipping a rendered mark anywhere.

---

## Do this yourself first

The first search is free and you have already done most of one. Paying someone to
tell you what a free search would have told you is the easiest money to waste here.

Search USPTO's trademark search system for **live** marks:

```
DRUMWISE          DRUM WISE         DRUMWIZE
DRUM-WISE         DRUMWISER         DRUMWIS*
```

Filter to **International Class 009** (electronic apparatus, the sensor) and
**Class 042** (software as a service, only relevant if the paid dashboard in
`FUTURE.md` happens). Look at `LIVE` status only — dead marks are not citable.

Then two non-USPTO checks that people skip:

- **Alabama Secretary of State** business-name search, plus any state you would sell
  into meaningfully. State registrations and common-law use do not appear in USPTO
  records.
- **Plain web search** for "drumwise" plus sensor, appliance, laundry, IoT. Rights
  come from use in commerce, so an unregistered product using the name matters.

If nothing live turns up in related goods, you have your answer. Engage an attorney
if something ambiguous appears, or when you are ready to file.

---

## What to send the attorney

### 1. The mark, exactly as it will be used

| | |
|---|---|
| Word mark | **DRUMWISE** (marks are filed in caps regardless of styling) |
| Full product name | drumwise Laundry Sensor |
| In-interface form | drumwise |
| Legal entity | drumwise LLC — **not yet formed**, see below |

### Capitalisation

**The wordmark is lowercase everywhere**, including sentence-initial position and
page titles. That is how lowercase brands work — adidas and danskin do not
capitalise at the start of a sentence either — and inconsistency is more noticeable
than the lowercase itself.

The category descriptor stays title case: **drumwise Laundry Sensor**. Same
construction as adidas Originals.

Applies in code to the page `<title>` elements, the auth realm the browser shows in
its sign-in dialog, and the setup SSID, which is fully lowercase:
`drumwise-setup-a4b3c2`.

**Trademark filings are the exception.** Marks are recorded in capitals as a matter
of convention — the application covers the word regardless of styling — so
`DRUMWISE` is correct in this document's clearance sections and in anything filed.

### "LLC" is a sequencing constraint, not a style choice

The footer on every device page reads **© 2026 drumwise LLC**. That entity does not
exist yet.

Claiming LLC status before formation misrepresents limited liability, and several
states treat it as a specific violation rather than a technicality. On a bench unit
it is harmless. **It must not reach a stranger before the filing does.**

That is already the trigger for the entity and the trademark — before a unit goes on
someone else's machine — so all three move together. `BRAND_ENTITY` in `src/web/logo.h`
is a single define, so reverting to a bare trade name is one line if the plan
changes.

The year is the **firmware release year**, not the current year: correct practice
for a copyright notice, and the only workable option since the device has no
real-time clock and would otherwise print `© 1970` before its first SNTP sync.
| Design mark | Two marks — blue droplet (washer), terracotta drum ring (dryer). SVG source in `src/web/logo.h`. **Ask whether these are worth protecting separately**; a design mark is a second application and a second fee |

Say explicitly that "Laundry Sensor" is intended as a generic descriptor and is not
being claimed.

### 2. Goods and services description

This is the single most important input — it decides which classes get searched and
what the eventual registration covers. Too narrow and you fail to cover the
product; too broad and you invite refusals.

**Class 009 (primary):**

> Wireless electronic sensors for monitoring the operating status and mechanical
> condition of household and commercial laundry appliances; electronic monitoring
> apparatus for detecting vibration; downloadable firmware for the foregoing.

**Class 042 (only if the paid tier happens):**

> Software as a service featuring software for monitoring laundry appliance status,
> utilisation and maintenance condition.

Ask whether Class 42 is worth filing now on an intent-to-use basis or deferring.
`FUTURE.md` deliberately does not commit to building it.

### 3. Use status — this determines the filing basis

| Question | Current answer |
|---|---|
| In use in commerce? | **No.** Two prototypes, own machines, no sales |
| First use date | None |
| Any sales, ads, or public offering? | None |
| Geographic scope intended | United States; direct online sales |

That means an **intent-to-use (Section 1(b))** application rather than use-based
1(a). Worth confirming, and worth asking what the deadline pressure is once filed.

### 4. Market and channels of trade

Relevant to likelihood-of-confusion analysis, so give it rather than making them
ask:

- **Buyers:** homeowners, and laundromat / multi-unit-housing laundry operators
- **Channels:** direct online sale; possibly Amazon later
- **Price point:** consumer hardware, tens of dollars
- **Not sold through:** appliance manufacturers, retail chains, trade distributors

### 5. What has already been cleared

Hand this over — it saves billable time:

**On DRUMWISE, the mark being cleared:**

| Item | Finding |
|---|---|
| USPTO, live marks | **Nothing found.** Searches run 9 Aug 2026 on uspto.gov: `DRUMWISE` exact, `drum*`, `*drum`, `*wise`. Nothing resembling DRUMWISE in any class, and nothing in Class 9 covering appliance or laundry monitoring |
| Exact-match web search | **Nothing.** Searches return hits for *drum* and for *wise* separately — query decomposition, not anyone using the compound. No commercial use of "drumwise" found in any class |

Worth noting for whoever reviews this: the `*wise` search returned marks, as
expected — the suffix is popular in monitoring and metering products. None
resembled DRUMWISE. That crowding is **favourable** rather than concerning: the
first element normally dominates a compound's commercial impression, and a suffix
used that widely is diluted, which is why all those marks already coexist with one
another.
| `drumwise.com` | Premium resale listing, $2,988. **Parked, not in use** — so no common-law rights attach, and the listing is itself evidence the term is unoccupied |
| `drumwiselaundry.com` | The domain being used |
| Alabama business entity search | **No records found**, 9 Aug 2026 |
| `drumwiselaundry.com` | Registered, $12.99 for the first year |

**A prior candidate was dropped, and an attorney will ask why.** DRUMBEAT was
abandoned after a clearance search found reg. 7434600 -- live, standard character,
**Class 042**, SaaS, in commerce since 2023. Class 9 hardware would likely have
coexisted, but Class 42 is what the paid dashboard in `FUTURE.md` would need, and a
live registration there made that path a real risk. No filing was ever made under
that name.

### 6. The applicant — settle this before filing

**The applicant should be whoever will own the mark.** Filing personally and then
forming an entity means recording an assignment afterwards: extra cost, extra
paperwork, and a gap in the chain of title that a future acquirer or investor will
ask about.

So the entity decision and the filing decision are the same decision. `ROADMAP.md`
puts the natural trigger for both at the same place — **before a unit goes on
someone else's machine**, which is Phase 1.

### 7. Scope of engagement, and what it costs

Rough 2026 ranges, for sanity-checking a quote rather than as a promise:

| Item | Typical |
|---|---|
| Standalone knock-out search | ~$150 |
| Full clearance search **and written opinion** | $300–800 |
| USPTO filing fee | **$350 per class**, plus surcharges — see below |
| Attorney fee for preparing and filing | Varies; often bundled |
| Office action response | $300–1,500 |
| **Bundle worth asking for** | **~$500 for comprehensive clearance search + single-class application** |

That last row is the one to shop for. Some firms bundle the search with the filing
for less than others charge for the search alone.

**Why the search is not optional insurance.** Roughly half of all applications draw
at least one office action, and responding costs as much as or more than a search
would have. A $500 clearance that prevents one refusal has paid for itself.

**Watch the USPTO surcharges** — they are new enough that quotes often omit them.
$350 is the base; add $200 for a custom free-form goods description not drawn from
the ID Manual, and $200 per extra 1,000 characters. This is a concrete reason to
have the attorney fit the description in section 2 above to ID Manual wording where
possible rather than writing prose.

**Ask for a "clearance search AND opinion".** A bare "search" gets a report with no
analysis, and the analysis is the part with legal value: documented good-faith
clearance can rebut a claim of *willful* infringement, which is what drives damages.
A search you ran yourself does not do that.

**Where to find someone:** Alabama State Bar IP section referral, the INTA member
directory, or firms advertising flat-fee trademark work.

Ask about insurance in the same conversation. An entity and product liability
coverage solve different problems, and people routinely assume the first covers the
second.

### 8. Why none of this is urgent yet

DRUMWISE is a coined compound with **zero hits** across USPTO exact search, `drum*`,
`*drum`, `*wise`, plain web search and the Alabama entity register. That is close to
the lowest-risk profile a mark can have, which means the marginal value of a
professional search is lower here than it would be for a dictionary word.

Combined with no sales, no advertising and nothing printed, the sensible trigger is
the same one as for the entity: **before a unit goes on someone else's machine.**

Do all three in one pass at that point — form the entity, commission the clearance,
file intent-to-use in Class 9 with **the entity** as applicant. Bundling avoids
recording an assignment later, and the 1(b) filing locks a priority date that does
not exist today.

---

## The deadline that actually matters

Renaming today costs a `sed` across two source strings and some documentation
headings. It stops being cheap at an identifiable point:

```
drumwise-setup-<id>     the setup SSID
                        -> printed on the physical label
                        -> printed in the packaging insert
```

After labels are printed, a rename means reprinting them. After enclosure tooling,
it means a tool change. **Finish the search before spending on labels, inserts or
tooling** — not before Phase 0, which puts two units on your own machines with
nothing printed at all.

---

## Where the name appears in the code

Two source strings and the SSID. Changing it is a three-line edit, not a refactor.

| Location | String |
|---|---|
| `src/web/portal_page.h` | `<title>drumwise Laundry Sensor setup</title>` |
| `src/web/portal_page.h` | `<h1>drumwise</h1>` |
| `src/web/netserver.h` | `<title>%s &middot; drumwise</title>` and the sub-line |
| `src/web/portal.h` | `snprintf(ap, ..., "drumwise-setup-%s", deviceId())` |

Documentation headings in `README.md`, `SETUP.md`, `TLS.md`.
