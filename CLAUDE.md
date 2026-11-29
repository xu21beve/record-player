# Record player

ESP32-S3 record player (`Record_Player/`, PlatformIO, Arduino core 2.0.17) plus a Cloudflare Pages site for songs (`web/`, see `web/README.md`).

## Build and run

- Firmware: `pio run -e freenove_esp32_s3_wroom` in `Record_Player/` (`pio` is `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`). Upload, monitor and `-t uploadfs` all use the native USB port (COM14).
- Site: `npm run dev` / `npm run deploy` in `web/`. Local tokens are in `web/.dev.vars`. Don't print them.
- `Record_Player/include/secrets.h` holds the Wi-Fi password and device token. It's gitignored. Never print it or commit it.

## Hardware gotchas already hit

- `Serial` is the native USB CDC (`ARDUINO_USB_CDC_ON_BOOT=1` in `platformio.ini`). The board default sends it to the UART port.
- On the ESP32-S3, LEDC PWM allows at most 14 bits. 16 makes `ledcSetup` fail silently.
- ESP8266Audio's `AudioOutputI2S::stop()` doesn't uninstall the driver. `LevelMeterI2S::stop()` overrides it, so keep that override.
- `mklittlefs` file names are limited to 32 characters, so keep files in `data/songs/` short.

## PN532 NFC integration (built, NOT connected yet)

The website and data plumbing are done. The reader driver compiles but nothing calls it. What already exists:

- **Site.** The Songs card has a "Pick songs by" toggle with two modes. "Record number" (`control: "slots"`) is the default. "NFC tag" (`control: "tags"`) shows a tag picker instead of the record picker.
  - `PATCH /api/settings {control}` sets the mode.
  - `PATCH /api/songs/:id {tag}` sets a song's tag (hex, one song per tag).
  - `/api/manifest` returns `control` and each song's `tag`.
  - `POST /api/device/status` accepts `tags` (seen tags, newest first, max 8) and `tag` (on the reader now). The tag picker lists these.
- **Firmware data.**
  - `Song::tag` is stored in `/songs/index.json` and filled by sync.
  - `storage::control()` returns `"slots"` or `"tags"` from the last sync.
  - `storage::findTag(uid, song)` looks up the song for a tag.
- **Driver.** `include/nfc_reader.h` / `src/nfc_reader.cpp` (`nfc::begin/update/present/uid/changed/recent`) is a non-blocking PN532 over I2C using `adafruit/Adafruit PN532`.
  - Pins and timings are in `include/pins.h`: `NFC_ENABLED` (false), `PIN_NFC_SDA` 15, `PIN_NFC_SCL` 16, `PIN_NFC_IRQ` 18, `PIN_NFC_RST` 21, `NFC_POLL_MS`, `NFC_ABSENT_MS`.
  - These pins are suggestions. Confirm with the user that they're free and broken out on the Freenove board.

Until it's connected, the player ignores `control` and always uses the ultrasonic distance bands. That holds even if the site is set to "NFC tag".

### To connect it (when the user has a PN532 wired)

1. **Wiring check with the user:**
   - PN532 VCC to 3.3 V, GND to GND, SDA and SCL to the pins above, IRQ to `PIN_NFC_IRQ`, RSTO/RST to `PIN_NFC_RST`.
   - DIP switches set to I2C (SEL0 = 1, SEL1 = 0 on the common red/blue boards).
   - Reader under the platter centre, nothing metal in between. Tags (NTAG213/215) go on the record labels.
2. **`pins.h`:** set `NFC_ENABLED = true`.
3. **`main.cpp` `setup()`:** after `wifisync::begin()`, add `if (NFC_ENABLED && !nfc::begin()) Serial.println("NFC reader FAILED");`, and `#include "nfc_reader.h"`.
4. **`main.cpp` `loop()`:**
   - Call `if (NFC_ENABLED) nfc::update();` every pass. It's non-blocking; keep it outside any timer.
   - Add a `useTags()` helper that returns `NFC_ENABLED && storage::control() == "tags"`. `storage::control()` reads flash, so cache it: refresh after each `wifisync::sync()` and at boot, not every loop.
   - When `useTags()` is true, react to `nfc::changed()` with a new `onTagChange()` instead of `detect.changed()` / `onPlatterChange()`. Keep the ultrasonic running, since `u` is still useful for debugging.
5. **`onTagChange()`**, mirroring `onPlatterChange()`:
   - Log `[nfc] tag <uid>` or `[nfc] removed`.
   - If not `autoMode`, stop there.
   - On a tag: `storage::findTag(nfc::uid(), s)`, then play it the way `playSong()` does: set `leds::setStyle`, call `audio::play`, and `motor::setSpeed(PLAY_SPEED)`. If no song has that tag, print `no song assigned to tag <uid> (pick it on the website)`.
   - On removal: same as the empty branch (`audio::stop()`, `motor::setSpeed(0)`, idle glow).
   - Refactor `playSong(int slot)` so both paths share it, e.g. `playSong(const Song&)` plus a slot wrapper.
   - The PN532 already debounces removal (`NFC_ABSENT_MS`), so don't add another debounce.
6. **`wifi_sync.cpp` `postStatus()`:**
   - Add `JsonArray t = doc["tags"].to<JsonArray>(); for (auto& u : nfc::recent()) t.add(u); doc["tag"] = nfc::uid();`, guarded by `NFC_ENABLED`, with `#include "nfc_reader.h"`.
   - This is what fills the site's tag picker.
   - Optional: when a new tag is first seen, call `wifisync::request()` so the site learns it right away instead of within 5 min.
7. **Serial command:** add `n` to print `nfc::present()`, `nfc::uid()` and `nfc::recent()`, and add it to `help()`.
8. **Build, then hand over to the user:**
   - Build with `pio run`.
   - The user then uploads, runs `n` with a tag on the reader, and checks that the tag shows up on the website after `s`.
   - Then they switch the site to "NFC tag", assign tags, `s` again, and `a` for auto mode.
9. **Docs:** update `web/README.md` (the firmware side) and remove the "NOT CONNECTED YET" notes in `pins.h`, `nfc_reader.h` and `nfc_reader.cpp`, plus this section's heading.
