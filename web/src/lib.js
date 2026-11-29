// Shared helpers for the Pages Functions: auth, JSON responses, the song manifest in R2.

export const SLOTS = 6; // record slots offered on the page (record 1..6); match RECORD_BANDS in the firmware
export const MAX_BYTES = 50 * 1024 * 1024; // largest upload accepted (the device has ~5.4 MB anyway)
export const ID_RE = /^[a-z0-9]{12}$/; // song ids we generate (12 lowercase hex chars)
export const CONTROLS = ["slots", "tags"]; // how the player picks a song: record number (distance sensor) or NFC tag
export const TAG_RE = /^[0-9a-f]{8,20}$/; // NFC tag id: 4, 7 or 10 bytes as lowercase hex
export const LIGHT_MODES = ["colors", "rainbow", "palette"]; // LED looks the firmware knows (leds::setStyle)
export const MAX_COLORS = 4; // palette size the firmware holds
const HEX_RE = /^#[0-9a-f]{6}$/; // "#rrggbb"
export const DEFAULT_LIGHTS = { mode: "colors", colors: [] }; // songs uploaded before lights existed

export function parseLights(v) { // validate a lights object from the page; returns {lights} or {error}
  if (!v || typeof v !== "object") return { error: "lights must be an object" }; // shape
  if (!LIGHT_MODES.includes(v.mode)) return { error: `lights.mode must be one of ${LIGHT_MODES.join(", ")}` }; // mode
  const colors = Array.isArray(v.colors) ? v.colors.map((c) => String(c).toLowerCase()) : []; // colours
  if (colors.length > MAX_COLORS || !colors.every((c) => HEX_RE.test(c))) return { error: `lights.colors must be up to ${MAX_COLORS} "#rrggbb" colours` }; // format
  if (v.mode === "palette" && !colors.length) return { error: "a palette needs at least one colour" }; // empty palette
  return { lights: { mode: v.mode, colors } }; // cleaned (colours kept in every mode so switching back restores the palette)
}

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
  const m = obj ? await obj.json() : { songs: [] }; // parsed, or empty on first use
  if (!CONTROLS.includes(m.control)) m.control = "slots"; // default: record numbers
  return m; // manifest
}

export async function writeManifest(env, manifest) { // save the song list
  await env.SONGS.put("manifest.json", JSON.stringify(manifest), { // write
    httpMetadata: { contentType: "application/json" }, // type
  });
}

export function publicSong(s) { // fields the device and page need
  return { id: s.id, title: s.title, size: s.size, etag: s.etag, slot: s.slot || 0, tag: s.tag || "", lights: s.lights || DEFAULT_LIGHTS, uploaded: s.uploaded }; // subset
}
