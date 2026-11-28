// Shared helpers for the Pages Functions: auth, JSON responses, the song manifest in R2.

export const SLOTS = 6; // record slots offered on the page (record 1..6); match RECORD_BANDS in the firmware
export const MAX_BYTES = 50 * 1024 * 1024; // largest upload accepted (the device has ~5.4 MB anyway)
export const ID_RE = /^[a-z0-9]{12}$/; // song ids we generate (12 lowercase hex chars)

const enc = new TextEncoder(); // for constant-time compares

function safeEqual(a, b) { // compare secrets without leaking timing
  const x = enc.encode(a), y = enc.encode(b); // bytes
  if (x.length !== y.length) return false; // different length: no match
  return crypto.subtle.timingSafeEqual(x, y); // Workers runtime constant-time compare
}

function bearer(request) { // token from "Authorization: Bearer <token>"
  const h = request.headers.get("Authorization") || ""; // header
  return h.startsWith("Bearer ") ? h.slice(7) : ""; // token or empty
}

export function isAdmin(request, env) { // the web page (ADMIN_TOKEN secret)
  return Boolean(env.ADMIN_TOKEN) && safeEqual(bearer(request), env.ADMIN_TOKEN); // configured and matching
}

export function isDevice(request, env) { // the ESP32 (DEVICE_TOKEN secret)
  return Boolean(env.DEVICE_TOKEN) && safeEqual(bearer(request), env.DEVICE_TOKEN); // configured and matching
}

export function json(data, status = 200) { // JSON response, never cached
  return new Response(JSON.stringify(data), { // body
    status, // HTTP status
    headers: { "content-type": "application/json", "cache-control": "no-store" }, // headers
  });
}

export const unauthorized = () => json({ error: "unauthorized" }, 401); // missing / wrong token
export const badRequest = (msg) => json({ error: msg }, 400); // invalid input

export async function readManifest(env) { // song list stored in R2
  const obj = await env.SONGS.get("manifest.json"); // fetch
  return obj ? await obj.json() : { songs: [] }; // parsed, or empty on first use
}

export async function writeManifest(env, manifest) { // save the song list
  await env.SONGS.put("manifest.json", JSON.stringify(manifest), { // write
    httpMetadata: { contentType: "application/json" }, // type
  });
}

export function publicSong(s) { // fields the device and page need
  return { id: s.id, title: s.title, size: s.size, etag: s.etag, slot: s.slot || 0, uploaded: s.uploaded }; // subset
}
