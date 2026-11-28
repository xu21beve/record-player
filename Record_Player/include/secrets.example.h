// secrets.example.h - copy to secrets.h (gitignored) and fill in. Never commit secrets.h.
#pragma once                                              // include once

#define WIFI_SSID "iPhone 7 Plus"                        // Wi-Fi network (2.4 GHz)
#define WIFI_PASS "heyomayo"                    // Wi-Fi password
#define SITE_HOST "record-player.pages.dev"               // Cloudflare Pages host (no https://, no trailing /)
#define DEVICE_TOKEN "paste-the-DEVICE_TOKEN-secret"      // same value as `wrangler pages secret put DEVICE_TOKEN`

// Root certificate of SITE_HOST, so the ESP32 can check it is really talking to your site.
// Find the issuer: open https://SITE_HOST in a browser > padlock > certificate > top of the chain (the root),
// export it as PEM (Base64) and paste it below, keeping the line breaks. Leave it out to skip the check (bring-up only:
// anyone on the same network could then impersonate the site and read the device token).
// #define SITE_ROOT_CA \
//   "-----BEGIN CERTIFICATE-----\n" \
//   "...\n" \
//   "-----END CERTIFICATE-----\n"
