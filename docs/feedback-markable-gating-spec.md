# Cycle feedback — only offer labels for markable (v3) cycles; move UI to Notifications

**Status:** ready to implement. Small follow-up to #25 (feedback labeling). Two
independent changes; low severity.

## Problem
When a unit's datalog holds a cycle record written by an earlier firmware, the
feedback UI offers to label it and then fails. The record count (`logcount` in
NVS) and the record itself both survive a reflash, so a bench unit reused across
versions keeps old records. `latestSequence()` decodes v1/v2/v3 alike, so
`buildStatusJson` reports the old record's `latest_seq` (e.g. 0). The LAN UI
enables the feedback buttons whenever `latest_seq !== null`
(`netserver.h`, `b.disabled=d.latest_seq===null`), so they are clickable.
Clicking POSTs `/api/feedback?seq=<n>` -> `markBySeq`, which refuses because the
record is not v3 (`bytes[0] != DATALOG_MAGIC`; old active-high feedback bits
cannot be relabeled in place on NOR flash). The client shows the generic
"Could not save feedback; refresh and retry."

Net: the UI advertises a labelable cycle the firmware then refuses. Only
reproduces when the latest record is non-v3 (a pre-1.24 record left in the ring);
clears once a v3 cycle completes. Low severity.

## Decision
Offer labeling only when the latest record is actually markable -- i.e. would be
accepted by `markBySeq` (decodes AND is v3). Report `latest_seq: null`
otherwise, so the existing `disabled = latest_seq===null` check greys the buttons
out with no further UI logic. Separately, move the Cycle feedback section from the
Status panel to the Notifications panel: labeling a cycle is the response to a
detection alert, so it belongs with the ntfy/MQTT controls.

## Design

### 1. Markable-latest accessor (src/health/datalog.h)
Add:
```
bool latestMarkableSequence(uint32_t& seq) const;
```
Return true + seq iff `written_ > 0`, the latest record (`written_ - 1`) decodes,
AND its stored marker is v3 (`bytes[0] == static_cast<uint8_t>(DATALOG_MAGIC)`) --
the same acceptance test `markBySeq` applies to the matched record. Factor that
test into a shared `recordIsMarkable(index)` helper used by BOTH this method and
`markBySeq`, so the two can never drift.

### 2. status.h — report markability, not mere existence
In `buildStatusJson`, feed `latest_seq` from `latestMarkableSequence()` instead
of `latestSequence()`; emit `null` when it returns false (as today). No
format-string change. `latest_seq` is consumed only by the feedback UI (status
emit + the `fseq`/disable/POST JS in `netserver.h`), so overloading it is safe;
if preferred, add a separate `latest_markable_seq` and point the buttons at it
instead -- either is acceptable, the shared-seq version is less code.

### 3. UI move (src/web/netserver.h)
Move the `<fieldset><legend>Cycle feedback</legend>...</fieldset>` block (~L826)
out of the Status tab panel into the Notifications tab panel, beside the ntfy/MQTT
controls. No change to the buttons or their JS -- the enable/disable already keys
off `latest_seq`, which is now correct. Portal (`portal_page.h`) has its own
feedback block and is out of scope.

### 4. Optional: clearer empty state
With buttons disabled, the "Label the latest logged cycle (none)" line already
reads sensibly. Optionally reword the helper text to distinguish "no cycle yet"
from a save failure. Not required for correctness.

## Tests
- `latestMarkableSequence`: `written_==0` -> false; latest record v3 -> true + its
  seq; latest record v2/v1 -> false; latest record v3 sitting after a v1/v2 in the
  ring -> true (only the latest record is checked).
- status JSON: only a non-v3 record present -> `latest_seq` is `null`; a v3 record
  present -> that seq.
- `markBySeq` behavior unchanged; existing feedback tests still pass.
- Build C6 mode-0 and battery; portal page still fits its buffer.

## Version
Patch bump: `1.25.0` -> `1.25.1` in `src/core/config.h` (bug fix, backward
compatible, no settings/data migration).

## Workaround (no firmware change)
On an affected bench unit, "Reset health baselines" / clearing the datalog drops
the stale pre-v3 record; once a real v3 cycle completes, labeling works. A field
unit flashed once from new never hits this.
