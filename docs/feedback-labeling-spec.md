# Ground-truth feedback labeling over ntfy (and GUI)

**Status:** ready to implement. Gates Phase 1: putting units on other people's
machines is worthless without a way for those people to label alerts
(`false_alarm` / `confirmed` / etc.), and today those flags can be set ONLY via
the MQTT `feedback` topic (`T_FEEDBACK` -> `dataLog.markLatest`, main.cpp ~L530).
Phase-1 users have no MQTT and no always-on GUI. This is the `FUTURE.md`
"portal feedback buttons" item, reshaped around the ntfy reality.

## The core problem
A battery unit (`POWER_MODE 1`) deep-sleeps; its LAN GUI is unreachable except in
a button-held maintenance window. The one channel always reachable is ntfy: the
user already gets the alert there. So feedback must come BACK through ntfy and be
**queued until the device next wakes**.

ntfy supports exactly this: notification **action buttons** (`Actions` header),
an **`http` action** that publishes on tap, server-side **message caching**
(~12 h on ntfy.sh, configurable self-hosted), and a **poll** endpoint
(`GET /<topic>/json?poll=1&since=<id>`) the device can read on wake.

## Flow
1. A health "needs attention" alert fires (`healthPublishFindings`, main.cpp
   ~L833). The ntfy push carries the **cycle log seq** and two action buttons:
   **[False alarm]** and **[Looks right]**.
2. User taps -> ntfy `http` action POSTs `"<seq>:false_alarm"` (or
   `"<seq>:confirmed"`) to a **feedback topic** (phone -> device).
3. On its next wake, while WiFi is up to publish, the device **polls** the
   feedback topic, reads queued tags, and applies each to the **specific record
   by seq**.

## Changes

### 1. `markBySeq` (src/health/datalog.h) -- new, replaces markLatest for feedback
`markLatest()` marks `written_-1`, which is wrong here: feedback arrives late
(minutes to hours), after newer cycles have logged. Add:
```
bool markBySeq(uint32_t seq, uint16_t flagsToSet);
```
Scan the available ring records (oldest..written_-1) for `r.seq == seq`, OR the
flags in, re-encode, write back. Return false if the seq is no longer in the
ring (aged out). Re-applying an already-set flag is idempotent -- no dedup needed
for correctness.

### 2. Alert carries seq + action buttons
- Extend `pushNotification()` (main.cpp ~L373) with an optional `actions` arg;
  when set, `http.addHeader("Actions", actions)`.
- At the health alert (`healthPublishFindings`), build the Actions string:
```
http, False alarm, <ntfyServer>/<fbTopic>, body=<seq>:false_alarm, clear=true;
http, Looks right, <ntfyServer>/<fbTopic>, body=<seq>:confirmed, clear=true
```
  (`clear=true` dismisses the notification after tap.)
- **Seq ordering detail:** `healthPublishFindings` runs BEFORE `logCycle` writes
  the record, so the seq isn't assigned yet at alert time. Fix: have
  `onCycleFinished` determine the upcoming log seq ONCE and pass it to both the
  alert path and `logCycle`, so the alert's seq matches the record that gets
  written. Do not reorder healthOnCycleFinished/logCycle (that ordering sets
  `lastHealthSeverity`).

### 3. Feedback topic (derived, no new setting)
Derive from the alert topic: `fbTopic = settings.ntfyTopic + "-fb"`. The phone
publishes there; the device polls there. Keep it separate from the alert topic so
the user's alert subscription isn't polluted with feedback echoes.

### 4. Wake-time poll (new inbound ntfy use)
The device only POSTs to ntfy today. Add, on wake when WiFi is connected (mode 1:
in `batteryWake` after connect; mode 0: in the service loop on a modest cadence):
```
GET <ntfyServer>/<fbTopic>/json?poll=1&since=<lastSeenId>
```
Parse the JSON-lines response; for each message body `"<seq>:<tag>"` map the tag
to its `DL_FLAG_*` and call `markBySeq`. Store `lastSeenId` (ntfy message id) in
NVS so the next poll fetches only new messages. The poll is one extra GET per
wake -- gate it to once per wake, and consider a minimum interval on a
frequently-motion-waking unit.

### 5. MQTT feedback path -- unify on seq
Change the existing `T_FEEDBACK` handler (main.cpp ~L530) to accept the same
`"<seq>:<tag>"` format and call `markBySeq`, so MQTT and ntfy feedback behave
identically and both target the right (not merely the latest) cycle.

### 6. GUI buttons -- secondary surface
Add the same tags as buttons on the LAN Status page and the maintenance portal
(mains/mode-0 units, and maintenance-window tagging). They POST to a small
authed handler that calls `markBySeq` for the currently shown cycle. This is the
*secondary* path; the ntfy actions are what make it work for sealed battery
units.

## Tag set
`false_alarm`, `confirmed` from the alert buttons. `fault_found` (a real fault
later confirmed, e.g. after a repair) fits the GUI/maintenance path or a later
follow-up action, not a one-tap alert button. `missed` (a load never reported)
CANNOT ride an alert button -- there is no notification to attach it to; leave it
to the GUI or a dedicated "report a missed load" action.

## Limits to design around
- **Ring aging:** feedback must arrive before the target seq scrolls out of the
  32-record ring. Fine at home; a busy laundromat needs a bigger ring or faster
  pickup.
- **Cache window:** a unit asleep longer than the ntfy cache (~12 h on ntfy.sh)
  misses feedback. Acceptable; self-hosted can extend it.
- **Security:** on public ntfy.sh the feedback topic is protected only by being
  unguessable, and it is derivable from the alert topic. Fine for *labels* (not
  control); self-hosted + auth tightens it, at the cost of a token in the
  button's http header.
- **Battery:** one extra GET per wake; keep it to once per wake.

## Tests
- `markBySeq`: marks the matching record, leaves others, returns false for an
  aged-out seq, idempotent re-apply.
- Feedback parse: `"<seq>:<tag>"` -> correct flag; malformed input rejected.
- Build C6 battery + mode-0. Page-size guard for any new GUI buttons.

## Do not
- Do not use `markLatest` for delayed feedback.
- Do not put the feedback token/credential in the alert body on public ntfy.sh.
- Do not block the wake path on the poll -- short timeout, best-effort.
