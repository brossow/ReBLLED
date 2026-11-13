# On-device test checklist

For a new fork build (`2.3.0-br.N`). Everything below needs the real controller, LED strip and printer; it can't be checked off-device.

## Before flashing

- [ ] USB cable (data, not charge-only) and a way to reach the board, in case the new build doesn't boot.
- [ ] Download a config backup: Backup/Restore page → **Download Config**. Keep it off the device; it contains your WiFi password and printer access code.
- [ ] Keep the official `BLLC_V2.3.0.bin` (USB, full flash) and `BLLC_V2.3.0.bin.ota` from the [2.3.0 release](https://github.com/DutchDevelop/BLLEDController/releases/tag/Release_V_2.3.0) for rollback.
- [ ] Open the Web Serial log in a second tab before uploading so you can watch the reboot.

## Flash

- [ ] `tools/flash.sh <device-ip>` (or Firmware Update page → upload `.firmware/BLLC_V2.3.0-br.N.bin.ota`).
- [ ] The page says "Upload complete. Rebooting...", and after the reboot the setup page shows **Firmware Version: 2.3.0-br.N**.
- [ ] Your settings survived (colors, timers, printer IP/serial).
- [ ] Web Serial log shows `[MQTT] connected` and the LEDs follow the printer.

## Security (set a WebUI login first)

On the WiFi setup page, enter a WebUI username and password and save (the device restarts).

- [ ] In a private browser window, `http://<device-ip>/config.json` asks for a login.
- [ ] After logging in, `/config.json` shows `hasPass`, `hasAccessCode`, `hasWebPass` and **no** password/access code values.
- [ ] WiFi setup page: password and access-code fields are empty with a "(saved - leave blank to keep)" placeholder. Saving without touching them keeps the device connected and the printer working.
- [ ] The network list loads after a short "scanning" wait, and network names display as plain text.
- [ ] Web Serial log page asks for the login and still shows live log lines, in **both Chrome and Safari**. (The log stream is a WebSocket; browsers can't prompt for a login on one, so they must reuse the page's login on their own. If Safari connects but shows no lines, that's this.)
- [ ] Changing to a different WiFi network with the password left blank is refused with "Enter the WiFi password for the new network."
- [ ] Optional: from a terminal, an upload without a login is refused (returns 401) and the device does **not** restart:
      `curl -s -o /dev/null -w "%{http_code}\n" -F "file=@/dev/null" http://<device-ip>/update`

## Reliability

- [ ] **Power-cut recovery:** unplug the router (or turn off the 2.4 GHz WiFi), power-cycle the controller, wait until the `BLLED_AP` hotspot appears (LEDs stay orange), then bring the network back. Within ~1–2 minutes it should restart and reconnect without anyone touching it. While it's still in AP mode, joining `BLLED_AP` should open the setup page (captive portal), and its network list should load (it may take up to ~15 s while a reconnect attempt finishes).
- [ ] **No freezes:** `python3 tools/ws_timing.py <device-ip> 60` reports ~60 messages and no gaps over 2 s (2.3.0: ~31 messages, a ~6 s gap every ~10 s). With RGB cycle mode on, the color moves smoothly with no pauses.
- [ ] **MQTT back-off:** temporarily enter a wrong access code. Web Serial shows `next attempt in 3 s`, then 6, 12, 24, 30 s (not continuous retries). Put the right code back; it reconnects.
- [ ] Printer list (WiFi setup page → printer search) still finds the printer.

## LEDs

- [ ] Color changes fade over about half a second instead of jumping.
- [ ] RGB cycle shows saturated colors and respects the brightness slider (try 20% vs 100%).
- [ ] A print start, finish (green) and door interaction behave as before.
- [ ] With **Control chamber light** on and **inactivity timeout** off: closing the door mid-print does **not** turn the LEDs or the chamber light off.
- [ ] If an HMS error turns the LEDs red, they return to normal when the error clears, with both debug-logging options off.
- [ ] Inactivity timeout still turns the lights off when idle.

## Added in br.2

- [ ] **Door quick-tap is off by default:** a quick open-and-close does nothing special (the strip just stays on).
- [ ] **Door quick-tap (opt-in):** set "Door Quick Open/Close Toggles LEDs" to 4 and save. With the strip on, open and close the door within ~4 s: the strip goes **off and stays off**. Tap again: it comes **back on** and stays on (no switch-off a moment later). A normal, slower open still turns it on. While the "finished" color shows, any door use (quick or slow) means "seen it": back to white, never off.
- [ ] Set it back to 0 afterwards: a quick tap no longer toggles.
- [ ] **Finish ending:** after a print, try each of *door*, *timer* and *whichever comes first* (a short timer, like 1 minute, makes this quick).
- [ ] **Rhythms:** finished = slow green pulse; a pause = blue pulse; an error = red blink (an easy one: pause the print, or pull the filament for a runout). Turning "Blink Errors, Pulse Pause / Finish" off makes them steady.
- [ ] **Live brightness:** drag the slider and the strip follows while you drag; reload the page and the new value has stuck.
- [ ] **LED mode:** choosing Color Test or RGB Cycle and then Replicate State works with one click each; only one is ever selected.
- [ ] **Clickable labels:** clicking the words beside a switch toggles it.

## v2 redesign (`2.3.0-br.3`, then `br.4` with the other pages redone)

The settings file changes format on the first boot (the old one is kept on the device as
`/blledconfig.v1.json`), so the backup below matters more than usual.

### Before flashing

- [ ] **Download a config backup** (Back up and restore → Download). It's your way back to br.2
      with every setting intact.
- [ ] USB cable and access to the board, in case it doesn't come back.
- [ ] Web Serial log open in a second tab to watch the boot.

### Flash and first look

- [ ] `tools/flash.sh <device-ip>`; it reports `2.3.0-br.3` once the device is back.
- [ ] The setup page is the new one; the bottom says **Firmware 2.3.0-br.3**.
- [ ] The setup dialog does **not** open (your migrated settings count as set up).
- [ ] Web Serial shows `[MQTT] connected`, and **no** "Access code not sent" line. (This is the
      real test of the certificate check: the X1C's certificate passed on the Mac, but the
      device's TLS library is a different version.)
- [ ] During boot the strip goes cyan while it connects, then to its normal color.
- [ ] Status bar: "Printer connected", a status sentence, and a strip preview that matches the
      real strip's color.
- [ ] Your settings came across: Look is **Custom** with your own colors (purple runout, green
      finish); idle and finish timing as before; HMS ignore list kept.

### Your strip and printer

- [ ] **Your LED strip** → choose **RGB + one white**, then **Check the wiring**: answer what
      you see for each output (R red, G green, B blue, WW or CW white, the other nothing). It
      should say "Found: RGB + one white" and which white output it uses. **Use this.**
- [ ] Tools → Color test with red, green, blue and white: each shows true. Stop.
- [ ] **Your printer** says "It reports itself as: X1 Carbon" (can take up to a minute after
      boot). If it shows a code instead, note it: that's a model code to add.
- [ ] **Run setup again** → step 1 lists your printer by the name it has in Bambu's app, marked
      "followed now". Choose "Enter its address by hand", type the printer's IP, **Look up**:
      "Found a Bambu Lab printer … ending ____" with the right last four digits. Then **Finish
      later** (nothing changes).
- [ ] Optional, disruptive: Run setup again with a wrong serial (change the last digit), Next.
      After the restart the status says the printer couldn't prove it's yours, the strip is
      dim red, and the printer's MQTT never sees the access code. Run setup again with the right
      serial to fix it.

### Lights

- [ ] Mode **Off**, **Always on**, **Follow the printer**: each applies at once, says "Saved",
      and the status bar explains it.
- [ ] Brightness: the strip follows while you drag; reload and it stuck.
- [ ] Status colors: **Preview** each row: 5 seconds in that color and rhythm, then back.
- [ ] Color cycle: smooth, no pauses. Wi-Fi strength: a color and the dBm in the status. Stop
      returns to normal each time.
- [ ] Door: quick open-and-close does nothing special. After the strip has gone idle (or set the
      idle time to 5 min to wait less), opening the door wakes it.
- [ ] Idle: the status counts down ("8 min left"), then "Off: no activity for 10 min".
- [ ] A print: preparing steps off (or your colors), printing white, finished = slow green pulse
      until the door opens. A pause = blue pulse.
- [ ] Settings stick through a restart (unplug and replug).
- [ ] No freezes: `python3 tools/ws_timing.py <device-ip> 60` → ~60 messages, no gap over 2 s.
- [ ] On a phone: the page fits, nothing scrolls sideways.
- [ ] Stability: after all of the above, Web Serial shows no restart you didn't cause (a crash
      shows as the boot banner reappearing). The web server's task got a bigger stack for the
      autosave; this is where a shortfall would show.

### The other pages (br.4)

- [ ] **Wi-Fi and login:** your network is preselected and the password says "Saved"; the
      followed printer is shown with a link to Run setup again (it opens the setup dialog).
      Saving without changes restarts and the page says "It's back".
- [ ] **Firmware update:** shows the installed version; picking the `.bin` (USB) file instead of
      `.bin.ota` is refused before uploading; installing the next build shows its version after
      the restart.
- [ ] **Back up and restore:** Download a backup saves `blled-backup-<date>-<time>.json`.
      Restoring that same file restarts and comes back with everything as it was.
- [ ] **Log:** lines appear live; scrolling up pauses, scrolling to the bottom resumes;
      Download saves a `.txt`.
- [ ] Every page: light and dark mode, and a phone.

### br.5

- [ ] Everything from the other pages above still works (they now send an `X-BLLED` header).
- [ ] From a terminal, a request without it is refused and changes nothing:
      `curl -s -o /dev/null -w "%{http_code}\n" -X POST http://<device-ip>/factoryreset` → 401
      with a login set (403 without one).
- [ ] `tools/flash.sh` prints the version before and after (it used a removed endpoint).

### br.6

- [ ] Wi-Fi and login: "This network has no password" is locked to what the scan says for a
      listed network, and free for "Another network". "Require a login" is ticked; blanking the
      username shows "Enter a username" instead of removing the login.

### ReBLLED 1.0.2: camera exposure refresh

- [x] Before flashing: with timelapse on, switch the camera resolution once in Bambu Studio after
      the first layer. Result (X1C): the recording stops and a new one starts; nothing after the
      switch is missed. Accepted, and noted in the setting and README.
- [ ] Setup page: **The printer's light and camera** has "Refresh the camera's exposure"; off
      after the update. `/api/status` shows `printer.camera` (`1080p` or `720p`).
- [ ] Turn it on and start a print. About 10 s after the strip lights for printing, the log shows
      `[Camera] Resolution 720p sent` (or 1080p), then the original one ~8 s later; the live view
      drops twice and comes back properly exposed, at the original resolution.
- [ ] The strip doesn't blink red during it (log: `Not-connected code ignored while it
      restarts`). Switching resolution by hand in Studio still blinks it red.
- [ ] Only once per print; a second print does it again.

### Going back to br.2

Upload `BLLC_V2.3.0-br.2.bin.ota` (Firmware update page or `tools/flash.sh`), then **restore
the backup you downloaded** (Back up and restore). br.2 reads the Wi-Fi and printer settings
from the new file but not the LED settings: it reads their absence as brightness 0 and no
colors, so without the restore the strip stays dark. The restore is required, not optional.

### Results

| Check | Result |
|---|---|
| Version, new page, no setup dialog | ✅ 2.3.0-br.3 on the status feed (page checks to come) |
| Connected through the certificate check | ✅ connected, not rejected (mbedtls 2.28 on the device accepts the X1C's chain) |
| Settings migrated | ✅ matches the pre-flash backup: Custom look (purple runout, plain green finish), door-or-30-min finish, chamber-light control → all four printer-light options, 5 HMS codes, check on |
| Wiring check (RGBW) | ✅ (author) |
| Model detected | ⚠️ the X1C announces `BL-P001`, not `3DPrinter-X1-Carbon`; mapping added after br.3 |
| Look up | ✅ printer answered, signed by Bambu Lab, right serial; the printer stayed connected during it (two TLS sessions at once) |
| Modes, brightness, previews, tools | ✅ (author) |
| Door, idle, print colors | ✅ test print (author). Door opens → printer light on; it goes off with the strip at idle (10 min), as designed |
| Restart keeps settings | ✅ (author) |
| No freezes | ✅ 61 status pushes in 60 s, max gap 1.05 s |
| Other pages (br.4) | ✅ (author) |
| br.5 flashed (through the logged-in browser tab) | ✅ back in 19 s, settings intact, connected and verified, model X1C, 61 pushes/min (max gap 1.04 s) |
| br.6 flashed (through the tab) | ✅ back in ~25 s, connected and verified; Wi-Fi page shows the saved network with "no password" locked off, login ticked |
| ReBLLED 1.0.0 flashed (through the tab) | ✅ back in ~25 s, connected and verified, model X1C, 61 pushes/min (max gap 1.04 s); page and footer show ReBLLED 1.0.0 |
| ReBLLED 1.0.1 flashed (through the tab) | ✅ back in ~27 s, settings intact, connected and verified, model X1C, status pushes steady (max gap 1.05 s); page footer shows 1.0.1, Help lists both dim red causes |
| br.7 flashed (through the tab) | ✅ back in ~24 s, connected and verified; the author's Custom colors unchanged |
| Camera exposure (X1C) | ⚠️ the preparing colors (white for nozzle cleaning and leveling, off for lidar) helped at first, but washed-out prints came back. A resolution switch in Studio mid-print always fixes it (the camera meters when its stream restarts), hence the 1.0.2 refresh. That switch raises `HMS_0500_0100_0002_0002` ("USB camera is not connected") for ~6 s, which blinked the strip red |
| Cross-site protection | ✅ without the header, a logged-in request to `/api/wifi-rescan` gets 403; without a login, the change endpoints get 401 |

## If something goes wrong

- Forgot the WebUI password: run the USB setup again (the web flasher's WiFi setup step). Setup over USB clears the WebUI login.

- Device boots but misbehaves: upload the official `BLLC_V2.3.0.bin.ota` on the Firmware Update page. The config format is unchanged.
- Device doesn't come back: flash `BLLC_V2.3.0.bin` over USB with the [web flasher](https://dutchdevelop.github.io/Universal-Flasher/), then restore the config backup.

## Results: 2.3.0-br.1 on the author's X1C controller

Flashed over the network (upload ~19 s, back in ~13 s); settings carried over unchanged.

| Check | Result |
|---|---|
| Version shown after reboot | ✅ 2.3.0-br.1 |
| Settings survived | ✅ full config identical to the pre-flash backup (except the printer IP, changed on purpose) |
| Secrets no longer exposed | ✅ `/config.json` has only `has*` flags; `/getConfig` has no access code |
| No main-loop freezes | ✅ 61 status pushes/min, max gap 1.0 s (2.3.0: 31/min, ~6 s gap every 10 s); also 75/75 s in RGB-cycle mode |
| MQTT back-off | ✅ `Connection Failed (-2)` → `next attempt in 30 s` while the printer was unreachable |
| Printer IP follow (SSDP) | ✅ followed a DHCP change and then a reservation change, each after the 2-minute guard |
| Fades | ✅ smooth ~0.5 s fade in both directions |
| RGB cycle | ✅ saturated colors, smooth, dims with the brightness slider |
| Door open/close | ✅ each event handled within a second (LEDs on, idle timer reset) |
| Door quick-toggle (open+close < 2 s) | ⚠️ works but rarely fires: door state arrives via ~1 s printer reports, so the 2 s window is hard to hit. **Unchanged from 2.3.0.** Candidate fix: widen to ~4 s. |
| Login protects everything | ✅ all 12 pages, `/update`, `/configrestore` and the Web Serial socket return 401 without it; refused uploads cause no restart |
| Web Serial behind the login | ✅ Chrome and Safari |
| Cold boot (unplug/replug) | ✅ back and connected to the printer in ~26 s |
| Power-cut recovery | ✅ Wi-Fi unavailable at boot → `BLLED_AP` up; retried once a minute for ~9 h; rejoined, restarted and reconnected 54 s after Wi-Fi returned |
| HMS color clears without debug logging | ⏳ not testable on demand; waiting for a real HMS error |
| Print start / finish colors | ⏳ next real print |

Found during testing (hardware, not firmware): the strip's red and green wires were swapped; fixed by rewiring.
