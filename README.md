# esoteric-time

Pebble watch face for unusual time formats

## Testing

Build the watchface, then run it in the emulator with logs captured:

```bash
pebble build
```

Start the log capture **before** installing:

```bash
# 1. kill any stale log streamer from earlier attempts
[ -f .pebble-logs.pid ] && kill "$(cat .pebble-logs.pid)" 2>/dev/null; rm -f .pebble-logs.pid

# 2. start log capture in background
PYTHONUNBUFFERED=1 pebble logs --emulator emery > pebble-logs.txt 2>&1 &
echo $! > .pebble-logs.pid

# 3. install/launch the watchface
pebble install --emulator emery

# 4. wait for the "window loaded" line
sleep 5

# 5. wake a tap so the tap handler logs immediately
pebble emu-tap --emulator emery
sleep 2

# 6. screenshot for the record
pebble screenshot --no-open --emulator emery shot.png
```

Now wait **at least 60–65 seconds** (the random refresh interval is 30–60 s), then stop
the log capture and read it:

```bash
sleep 65
kill "$(cat .pebble-logs.pid)" 2>/dev/null
cat pebble-logs.txt
```

### Expected log output

- `window loaded: sec_day=NNNNN` — once at launch.
- `tap refresh fired: sec_day=NNNNN` — immediately after `emu-tap`.
- `refresh timer fired: sec_day=NNNNN` — once per 30–60 s; `sec_day` should increase by
  roughly the elapsed seconds. Waiting ~65 s should produce 1–2 timer lines.

If the timer lines never appear, the `AppTimer` is not surviving; investigate before
moving on.
