# Archived brand assets

## Lockup v1 (superseded)

A square tile beside a complete wordmark: the tile carried a "d", and "drumwise"
was set again in full next to it. The letter therefore appeared twice.

Superseded by v2, where the wordmark overflows the tile and the mark's letter IS
the "d" of "drumwise". Kept here because it is the mark used in every document,
screenshot and photograph produced before this change, and those references need
something to point at.

| File | What it is |
|---|---|
| `drumwise-logo-v1-light.svg` | v1 lockup, light backgrounds |
| `drumwise-logo-v1-dark.svg` | v1 lockup, dark backgrounds |
| `drumwise-logo-v1-light-3x.png` | 1560 x 360, for documents that cannot place SVG |
| `drumwise-logo-v1-dark-3x.png` | as above, on the dark page ground |
| `drumwise-icon-v1.svg` | the v1 tile on its own |

## Note on the icon

`drumwise-icon-v1.svg` is archived for completeness, but the icon was NOT
superseded — `brand/drumwise-icon.svg` still uses this geometry and remains the
app icon and favicon. A container is required there: the letter stands alone with
no wordmark to continue into, and at 28 px the v2 lockup is unreadable.

So the brand deliberately runs two marks:

- **icon** — square tile, letter alone. Favicons, app icons, anywhere small.
- **lockup** — wordmark overflowing the tile. Cards, headers, anywhere with room.

Both are generated from one set of constants in `tools/make_brand_assets.py`, so
they cannot drift apart.

## Do not delete

These files are referenced by dated material. Regenerating v1 from the current
generator is not possible — the constants have changed.
