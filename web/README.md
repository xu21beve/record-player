# Record player song site

A small Cloudflare Pages site for adding songs to the ESP32 record player over Wi-Fi.

Browsers won't let an HTTPS page send files to a device on your home network, so the site doesn't talk to the player directly:

1. The page uploads each MP3 to a Cloudflare R2 bucket.
2. The player checks the site every 5 minutes, and on the `s` serial command. It downloads new songs into its flash and deletes removed ones.
3. The player then reports its free space and song list, which the page shows.

## API

| Route | Method | Who | What |
|---|---|---|---|
| `/api/songs` | GET / POST | page (`ADMIN_TOKEN`) | list songs / upload an MP3 (multipart field `file`) |
| `/api/songs/:id` | GET | page or player | the MP3 |
| `/api/songs/:id` | PATCH / DELETE | page | `{title, slot, tag, lights}` (slot 1–6 = which record plays it, 0 = none; tag = NFC tag id in hex, "" = none; lights below) / remove |
| `/api/settings` | PATCH | page | `{control: "slots" \| "tags"}`: pick songs by record number or by NFC tag |
| `/api/manifest` | GET | player (`DEVICE_TOKEN`) | `{control, songs:[{id,title,size,etag,slot,tag,lights}]}` |

`lights` sets how the LED ring looks while the song plays: `{"mode": "colors" | "rainbow" | "palette", "colors": ["#rrggbb", ...]}`. `colors` is a slowly shifting hue, `rainbow` is a rainbow turning around the ring, and `palette` blends 1–4 of your colours (one colour = a single colour). In every mode, brightness follows the music. Changes reach the player at its next sync without downloading the song again.
| `/api/device/status` | POST / GET | player / page | player report (free space, songs, signal), last seen |

Tokens are sent as `Authorization: Bearer <token>`. Both are Pages secrets, never stored in the repo.

## One-time setup

```bash
cd web
npm install
npx wrangler login
npx wrangler r2 bucket create record-player-songs
npx wrangler pages project create record-player --production-branch main
npx wrangler pages secret put ADMIN_TOKEN --project-name record-player    # long random string: you type it on the page
npx wrangler pages secret put DEVICE_TOKEN --project-name record-player   # another one: goes in the firmware's secrets.h
```

To generate a random token: `node -e "console.log(require('crypto').randomBytes(24).toString('base64url'))"`.

## Deploy

```bash
npm run deploy        # wrangler pages deploy -> https://record-player.pages.dev
```

## Run locally

Put the tokens in `.dev.vars` (gitignored):

```
ADMIN_TOKEN=dev-admin
DEVICE_TOKEN=dev-device
```

Then run:

```bash
npm run dev           # http://localhost:8788, with a local R2 bucket in .wrangler/
curl -H "Authorization: Bearer dev-device" http://localhost:8788/api/manifest
```

## Firmware side

1. Copy `Record_Player/include/secrets.example.h` to `secrets.h`.
2. Fill in your Wi-Fi details, `SITE_HOST` (e.g. `record-player.pages.dev`), `DEVICE_TOKEN`, and the site's root certificate (`SITE_ROOT_CA`). The steps are in that file.

## Limits

- The player has about 5.4 MB of song space. That's one song at a typical 128 kbps × 3.5 min (about 3.3 MB), or about three at 64 kbps mono.
- The page warns when an upload won't fit. A song too big for the player stays on the site until you delete something.
