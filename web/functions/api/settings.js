// /api/settings  PATCH = site-wide settings (page, ADMIN_TOKEN). Currently {control: "slots" | "tags"}:
// whether the player picks a song by record number (distance sensor) or by the record's NFC tag.
import { CONTROLS, isAdmin, json, unauthorized, badRequest, readManifest, writeManifest } from "../../src/lib.js";

export async function onRequestPatch({ request, env }) { // change settings
  if (!isAdmin(request, env)) return unauthorized(); // page only
  let body; // JSON body
  try { body = await request.json(); } catch { return badRequest("expected JSON"); } // parse
  const m = await readManifest(env); // manifest (settings live in it so the player gets them in one request)
  if (body.control !== undefined) { // control mode
    if (!CONTROLS.includes(body.control)) return badRequest(`control must be one of ${CONTROLS.join(", ")}`); // validate
    m.control = body.control; // set
  }
  await writeManifest(env, m); // save
  return json({ control: m.control }); // current settings
}
