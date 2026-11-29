// /api/device/status  POST = the record player reports in (DEVICE_TOKEN), GET = shown on the page (ADMIN_TOKEN)
import { isAdmin, isDevice, json, unauthorized, badRequest } from "../../../src/lib.js";

export async function onRequestPost({ request, env }) { // device report
  if (!isDevice(request, env)) return unauthorized(); // device only
  const text = await request.text(); // body
  if (text.length > 16384) return badRequest("too large"); // sanity limit
  let body; // parsed
  try { body = JSON.parse(text); } catch { return badRequest("expected JSON"); } // parse
  const status = { // keep known fields only
    fw: String(body.fw || ""), // firmware version
    free: Number(body.free) || 0, total: Number(body.total) || 0, // flash space
    ip: String(body.ip || ""), rssi: Number(body.rssi) || 0, // network
    songs: Array.isArray(body.songs) ? body.songs.slice(0, 100).map((s) => ({ id: String(s.id), size: Number(s.size) || 0 })) : [], // songs on the device
    tags: Array.isArray(body.tags) ? body.tags.map((t) => String(t).toLowerCase()).filter((t) => /^[0-9a-f]{8,20}$/.test(t)).slice(0, 8) : [], // NFC tags seen recently (newest first)
    tag: /^[0-9a-f]{8,20}$/.test(String(body.tag || "")) ? String(body.tag) : "", // tag on the reader right now
    lastSeen: new Date().toISOString(), // server time
  };
  await env.SONGS.put("device.json", JSON.stringify(status), { httpMetadata: { contentType: "application/json" } }); // store
  return json({ ok: true }); // done
}

export async function onRequestGet({ request, env }) { // page view
  if (!isAdmin(request, env)) return unauthorized(); // page only
  const obj = await env.SONGS.get("device.json"); // last report
  return json(obj ? await obj.json() : null); // report or null (never seen)
}
