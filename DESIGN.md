# esoteric-time — Design

A Pebble watchface that shows the current time in unusual formats. The user picks
one format in the watchface settings on the phone.

Target: **emery** (Pebble Time 2, 200x228, 64-color) only for now.

---

## 1. Formats

Let `sec_day = tm_hour * 3600 + tm_min * 60 + tm_sec` (0 … 86399), from the
`struct tm` returned by `localtime()` for the watch's current time, i.e. **local** time.

| # | Name | Formula | Display | Example (13:45:30) |
|---|------|---------|---------|--------------------|
| 0 | Seconds since midnight | `sec_day` | 5-digit integer + `s` | `49530` `s` |
| 1 | Seconds to end of day | `86400 - sec_day` | 5-digit integer + `s` | `36870` `s` |
| 2 | Decimal time | `p = sec_day * 100000 / 86400` → `h = p/10000`, `m = (p/100)%100`, `s = p%100` | `h:mm:ss` | `5:73:26` |
| 3 | SI time (elapsed this year) | `e = tm_yday * 86400 + sec_day`, auto-scaled: `<1e3` → `e s`, `<1e6` → `e/1e3 ks`, else `e/1e6 Ms` | value + unit | `12.345` `Ms` |

Notes:

- **Decimal time** = French decimal time (day split into 10 hours × 100 minutes ×
  100 seconds), a 24 h day = `1.00000` day. At 12:00:00 it shows `5:00:00`.
- **SI time** uses local midnight on Jan 1 as the year start (`tm_yday == 0`).
  The watch reports local calendar fields, so a DST shift makes it differ from
  "true" elapsed wall-clock seconds by one hour in summer; this is accepted
  because all other formats are local-time too.
- **Integer arithmetic only** (no floating point): scaling uses integer
  multiply/divide and `snprintf` for the decimal point.
- **Width**: the longest values are 5 digits (`86399`), `5:73:26` (7 chars) and
  `12.345` (6 chars). All fit inside the 192 px value box at the chosen font;
  verified by screenshot at implementation time.

---

## 2. Refresh strategy

Every format has second-level granularity, so `MINUTE_UNIT` is not enough. The watchface will use
a **random 30–60 s interval** to save battery.

- One self-rescheduling `AppTimer`:
  `delay = 30000 + (rand() % 30001)` ms, seeded from `time(NULL)`.
- On fire: recompute the value from `time()`/`localtime()`, redraw, re-arm with
  a fresh random delay.
- Average wakeups: 2/min instead of 1/min (MINUTE_UNIT) and 60/min
  (SECOND_UNIT).
- No `tick_timer_service` subscription is needed; if a minute tick is kept for
  anything else it must be `MINUTE_UNIT`.
- Consequence: the displayed value can lag the true value by up to 60 s.
  Accepted (it is the requested trade-off). The progress bar moves in the same
  step.
- **Tap to refresh**: subscribe with `accel_tap_service_subscribe()`; on tap,
  recompute the displayed value, redraw, and re-arm the random timer so the
  next automatic refresh is also 30–60 s away. Unsubscribe in `deinit()`.

---

## 3. Display design (emery 200x228)

Minimal, dark, high-contrast:

```
SCREEN_WIDTH  = 200   SCREEN_HEIGHT = 228
bounds taken from layer_get_bounds(); positions below are the emery values.
```

| Element | Rect | Detail |
|---------|------|--------|
| Background | full | black (`GColorBlack`) |
| Format label | (8, 18, 184, 20) | centered, uppercase, small font, accent color. `SINCE MIDNIGHT` / `TO MIDNIGHT` / `DECIMAL TIME` / `SI TIME` |
| Main value | (0, 72, 200, 56) | centered, `FONT_KEY_LECO_42_NUMBERS` (no LECO 48 exists in the SDK — 42 or 60), white |
| Unit suffix | (8, 132, 184, 20) | centered, small font, light gray. `s` / `ks` / `Ms` / empty for decimal |
| Day progress bar | (20, 196, 160, 6) | track `GColorDarkGray`, fill = accent, width `160 * sec_day / 86400`, rounded 3 px |

- Accent color per format (64-color palette), e.g. cyan for seconds, orange for
  countdown, green for decimal, purple for SI — exact picks at implementation.
- All text is drawn with centered `TextLayer`s, so the layout uses the same
  coordinates for both rectangular and round targets; the outer 20 px of the
  corners stay empty.
- No buttons: Up/Down are the system timeline and Select opens the launcher.
  Input is limited to phone settings and an accelerometer tap that forces an
  immediate refresh (recomputes the value and re-arms the random timer).

### Layout check (emery)

```
label    18 → 38      ✓
value    72 → 128     ✓  (56 px high box; LECO 42 line ≈ 48)
unit    132 → 152     ✓
bar     196 → 202     ✓  (26 px bottom margin)
```

Nothing crosses x=0/200 or y=228; all elements horizontally centered at x=100.

---

## 4. Settings

The format is chosen in the phone app's watchface settings.

**Message key** (added to `package.json` `messageKeys`):
`FORMAT` — uint8, 0..3.

**Watch side (C):**
- Default `s_format = 0` (seconds since midnight).
- Persisted in persistent storage (`persist_write_int(0, s_format)`), so the
  face works before the phone app is ever opened.
- `app_message_register_inbox_received()` **before** `app_message_open(64, 64)`.
- On `FORMAT` tuple: store, persist, redraw immediately (so the new format
  shows without waiting for the timer).

**Phone side (pkjs):**
- **Clay**: `pebble package install pebble-clay` + `src/pkjs/config.js` with a
  single `Select` component (one entry per format, values 0..3). Clay handles
  the config page, persistence (`localStorage`), and decoding.
- `src/pkjs/index.js`: on `ready` and on Clay's settings close, read the stored
  format value and send `{ FORMAT }` via `Pebble.sendAppMessage()`.
- The merged Settings payload maps the selected value onto the `FORMAT` key.

**Other package.json changes:**
- `"watchapp": { "watchface": true }` (currently `false` — the repo was
  configured as a watchapp, not a watchface).
- `"messageKeys": ["FORMAT"]` (replacing the unused `"dummy"`).
- `"targetPlatforms": ["emery"]` (trimmed from emery/flint/gabbro; the layout is
  emery-only for now, other platforms can be a second pass).
- `enableMultiJS` is already `true`.
- No extra `capabilities` needed.

---

## 5. File plan

| File | Change |
|------|--------|
| `package.json` | watchface flag, messageKeys, targetPlatforms |
| `wscript` | none — already globs `src/c/**/*.c` and `src/pkjs/**/*.js` |
| `src/c/esoteric.c` | rewritten: window, 4 text layers, progress-bar `Layer`, format math, timer, tap refresh, persistence, AppMessage |
| `src/pkjs/index.js` | new — Clay wiring: re-send stored `FORMAT` on `ready` and settings close |
| `src/pkjs/config.js` | new — Clay config with one `Select` component for the format |
| `DESIGN.md` | this document |

Resource/GPath allocation: no images or fonts bundled; all text uses system
fonts; the progress bar draws a `graphics_fill_rect`. All layers created in
`window_load`, destroyed in `window_unload`; `persist_*` and `app_message_*`
init/deinit in `init()`/`deinit()`; timer cancelled in `deinit()`.

---

## 6. Build & verification plan

1. `pebble build` → must produce `build/esoteric-time.pbw`.
2. `pebble install --emulator emery` → screenshot each format:
   - `screenshot_format0_emery.png` … `screenshot_format3_emery.png`.
   - To switch format in the emulator without the phone app, either drive the
     settings page or temporarily change the default format constant and
     rebuild; final build keeps default 0.
3. Check screenshots against the skill's visual checklist (no cropping, centered,
   correct colors, readable, correct numbers for the current time).
4. Confirm the timer fires: `pebble logs` shows a redraw log line each 30–60 s.
5. Confirm tap-to-refresh: `pebble emu-tap --emulator emery` triggers an
   immediate redraw (log line + updated value in a screenshot).
6. Run `create_app_icons.py` for store icons (optional, at delivery).

**Environment note:** the `pebble` tool currently fails to start inside the
agent's nono sandbox because it needs `~/Library/Application Support/Pebble SDK`
(denial confirmed with `nono why`). Build/emulator commands will be requested
from a human, or run in a session with that directory granted.

---


