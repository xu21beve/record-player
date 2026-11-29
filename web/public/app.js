// Record player song page: sign in with the admin token, upload MP3s, assign records, see the player's status.
"use strict";

const TOKEN_KEY = "rp-admin-token"; // localStorage key
const MARGIN = 64 * 1024; // the firmware keeps this much flash free
let token = ""; // admin token
let songs = []; // current list
let slots = 6; // record slots (from the API)
let device = null; // last player report
let control = "slots"; // how the player picks a song: "slots" (record number) or "tags" (NFC tag)

const $ = (id) => document.getElementById(id); // element by id
const LIGHT_LABELS = { colors: "Shifting colours", rainbow: "Rainbow", palette: "My colours" }; // LED looks (firmware leds::setStyle)
const MAX_COLORS = 4; // palette size the player holds
const SUGGESTED = ["#ff7a1a", "#3d6bff", "#ff3da5", "#2fd18a", "#ffd23d"]; // colours offered when adding to a palette

function store(get, value) { // localStorage, tolerant of blocked storage
  try { return get ? localStorage.getItem(TOKEN_KEY) || "" : (value ? localStorage.setItem(TOKEN_KEY, value) : localStorage.removeItem(TOKEN_KEY)); } // read / write
  catch { return ""; } // storage unavailable: the token lasts for this visit only
}

function mb(bytes) { return (bytes / 1048576).toFixed(bytes < 10485760 ? 2 : 1) + " MB"; } // size text

function ago(iso) { // "3 min ago"
  const s = Math.round((Date.now() - new Date(iso).getTime()) / 1000); // seconds
  if (s < 90) return "just now"; // recent
  if (s < 5400) return Math.round(s / 60) + " min ago"; // minutes
  if (s < 129600) return Math.round(s / 3600) + " h ago"; // hours
  return Math.round(s / 86400) + " days ago"; // days
}

async function api(path, opts = {}) { // authorised fetch
  const res = await fetch(path, { ...opts, headers: { ...(opts.headers || {}), Authorization: "Bearer " + token } }); // request
  if (res.status === 401) { signOut("That token was not accepted."); throw new Error("unauthorized"); } // bad token
  const body = res.headers.get("content-type")?.includes("json") ? await res.json() : null; // JSON body
  if (!res.ok) throw new Error(body?.error || res.statusText); // API error
  return body; // data
}

function el(tag, props = {}, ...children) { // tiny DOM builder (textContent only, no HTML injection)
  const e = document.createElement(tag); // element
  Object.assign(e, props); // properties
  for (const c of children) e.append(c); // children
  return e; // element
}

function deviceFree() { // space left on the player once pending songs arrive
  if (!device) return null; // never reported
  const onDevice = new Set(device.songs.map((s) => s.id)); // ids already there
  const pending = songs.filter((s) => !onDevice.has(s.id)).reduce((a, s) => a + s.size, 0); // still to download
  return device.free - pending - MARGIN; // estimate
}

function renderDevice() { // player panel
  const box = $("device-body"); // container
  box.replaceChildren(); // clear
  if (!device) { box.append(el("p", { className: "empty", textContent: "The player hasn't reported in yet. It does after its first sync (power it on with Wi-Fi set up)." })); return; } // never seen
  const onDevice = new Set(device.songs.map((s) => s.id)); // synced ids
  const synced = songs.filter((s) => onDevice.has(s.id)).length; // count
  const stat = (v, label) => el("div", { className: "stat" }, el("b", { textContent: v }), el("span", { textContent: label })); // one figure
  box.append( // figures
    stat(ago(device.lastSeen), "last seen"), // when
    stat(mb(device.free), "free on player"), // space
    stat(`${synced} / ${songs.length}`, "songs synced"), // progress
    stat(`${device.rssi} dBm`, "Wi-Fi signal"), // signal
  );
}

function lightsEditor(s) { // how the LEDs look while this song plays
  const lights = s.lights || { mode: "colors", colors: [] }; // current (older songs have none)
  const save = (mode, colors) => patch(s.id, { lights: { mode, colors } }); // send
  const box = el("div", { className: "lights" }, el("span", { className: "lights-label", textContent: "Lights" })); // row
  const mode = el("select", { ariaLabel: `Lights for ${s.title}` }); // look
  for (const [value, textContent] of Object.entries(LIGHT_LABELS)) mode.append(el("option", { value, textContent })); // options
  mode.value = lights.mode; // current
  mode.addEventListener("change", () => save(mode.value, mode.value === "palette" && !lights.colors.length ? [SUGGESTED[0]] : lights.colors)); // a new palette starts with one colour
  box.append(mode); // add
  if (lights.mode !== "palette") return box; // colours only for a palette
  lights.colors.forEach((c, i) => { // each colour
    const pick = el("input", { type: "color", value: c, className: "swatch", ariaLabel: `Colour ${i + 1}` }); // picker
    pick.addEventListener("change", () => save("palette", lights.colors.map((x, j) => (j === i ? pick.value : x)))); // recolour
    const chip = el("span", { className: "chip" }, pick); // picker + remove
    if (lights.colors.length > 1) { // keep at least one
      const rm = el("button", { type: "button", className: "ghost tiny", textContent: "×", ariaLabel: `Remove colour ${i + 1}` }); // remove
      rm.addEventListener("click", () => save("palette", lights.colors.filter((_, j) => j !== i))); // drop it
      chip.append(rm); // add
    }
    box.append(chip); // add
  });
  if (lights.colors.length < MAX_COLORS) { // room for another
    const add = el("button", { type: "button", className: "ghost plain", textContent: "+ Colour" }); // add
    add.addEventListener("click", () => save("palette", [...lights.colors, SUGGESTED.find((c) => !lights.colors.includes(c)) || "#ffffff"])); // next suggestion
    box.append(add); // add
  }
  box.append(el("span", { className: "hint", textContent: lights.colors.length === 1 ? "one colour, brightness follows the music" : "blends around the ring, brightness follows the music" })); // what it does
  return box; // row
}

const fmtTag = (t) => t.toUpperCase().match(/../g).join(":"); // "04a2b3" -> "04:A2:B3"

function tagPicker(s) { // which NFC tag plays this song
  const known = [...new Set([...(device?.tags || []), ...songs.map((x) => x.tag).filter(Boolean)])]; // seen by the player + already assigned
  const sel = el("select", { ariaLabel: `NFC tag for ${s.title}` }); // picker
  sel.append(el("option", { value: "", textContent: "No tag" })); // unassigned
  for (const t of known) { // each tag
    const owner = songs.find((x) => x.tag === t && x.id !== s.id); // used by another song?
    const notes = [device?.tag === t ? "on the player now" : "", owner ? `used by "${owner.title}"` : ""].filter(Boolean).join(", "); // context
    sel.append(el("option", { value: t, textContent: fmtTag(t) + (notes ? ` (${notes})` : "") })); // option
  }
  sel.append(el("option", { value: "__enter", textContent: "Enter a tag ID…" })); // manual entry
  sel.value = s.tag || ""; // current
  sel.addEventListener("change", () => { // save
    if (sel.value !== "__enter") return patch(s.id, { tag: sel.value }); // picked one
    const typed = prompt("NFC tag ID (hex, e.g. 04:A2:B3:C4:D5:E6:80):", s.tag ? fmtTag(s.tag) : ""); // ask
    if (typed === null) { sel.value = s.tag || ""; return; } // cancelled
    patch(s.id, { tag: typed }); // the server cleans and validates it
  });
  return sel; // picker
}

function renderControl() { // the slots / tags toggle and its hint
  for (const r of document.querySelectorAll('input[name="control"]')) r.checked = r.value === control; // state
  $("control-hint").textContent = control === "tags"
    ? "Each record has an NFC tag sticker. Put a record on the player and its tag shows up in the list below (needs the NFC reader set up on the player). The player switches over at its next sync."
    : "The player tells records apart by their height on the platter (records 1–" + slots + "). The player switches over at its next sync."; // explain
}

function renderSongs() { // song list
  const box = $("songs"); // container
  box.replaceChildren(); // clear
  if (!songs.length) { box.append(el("p", { className: "empty", textContent: "No songs yet. Add one above." })); return; } // empty
  const onDevice = new Set((device?.songs || []).map((s) => s.id)); // synced ids
  for (const s of songs) { // each song
    const title = el("input", { className: "title", value: s.title, ariaLabel: "Title" }); // editable title
    title.addEventListener("change", () => patch(s.id, { title: title.value })); // save on change
    let sel = el("select", { ariaLabel: "Record" }); // record slot
    sel.append(el("option", { value: "0", textContent: "No record" })); // unassigned
    for (let i = 1; i <= slots; i++) sel.append(el("option", { value: String(i), textContent: `Record ${i}` })); // slots
    sel.value = String(s.slot || 0); // current
    sel.addEventListener("change", () => patch(s.id, { slot: Number(sel.value) })); // save
    if (control === "tags") sel = tagPicker(s); // NFC mode: pick a tag instead of a record number
    const del = el("button", { className: "ghost del", textContent: "Delete", ariaLabel: `Delete ${s.title}` }); // delete
    del.addEventListener("click", () => remove(s)); // handler
    const state = !device ? "" : onDevice.has(s.id) ? " · on the player" : " · waiting for the player to download"; // sync state
    box.append(el("div", { className: "song" }, title, sel, del, lightsEditor(s), el("div", { className: "meta", textContent: mb(s.size) + state }))); // row
  }
}

async function load() { // fetch everything
  const [list, dev] = await Promise.all([api("/api/songs"), api("/api/device/status")]); // songs + device
  songs = list.songs; slots = list.slots; control = list.control || "slots"; device = dev; // store
  renderDevice(); renderControl(); renderSongs(); // draw
}

async function setControl(value) { // switch record number <-> NFC tag
  const before = control; control = value; renderControl(); renderSongs(); // show it right away
  try { control = (await api("/api/settings", { method: "PATCH", headers: { "content-type": "application/json" }, body: JSON.stringify({ control: value }) })).control; } // save
  catch (e) { control = before; alert("Could not save: " + e.message); } // undo
  renderControl(); renderSongs(); // redraw
}

async function patch(id, change) { // title / slot / tag / lights
  try { songs = (await api(`/api/songs/${id}`, { method: "PATCH", headers: { "content-type": "application/json" }, body: JSON.stringify(change) })).songs; } // save
  catch (e) { alert("Could not save: " + e.message); } // report
  renderSongs(); // redraw (moving a slot clears it on the other song)
}

async function remove(s) { // delete
  if (!confirm(`Delete "${s.title}"? It is removed from the player at its next sync.`)) return; // confirm
  try { await api(`/api/songs/${s.id}`, { method: "DELETE" }); await load(); } // delete + refresh
  catch (e) { alert("Could not delete: " + e.message); } // report
}

function upload(file) { // send one MP3 (XHR for progress)
  const msg = $("upload-msg"); // status line
  if (!/\.mp3$/i.test(file.name) && file.type !== "audio/mpeg") { msg.textContent = "Only MP3 files are supported."; return; } // type
  const free = deviceFree(); // player space
  if (free !== null && file.size > free && !confirm(`This song is ${mb(file.size)} but the player only has about ${mb(Math.max(free, 0))} free. It won't be downloaded until you delete something. Upload anyway?`)) return; // won't fit
  const form = new FormData(); form.append("file", file); // body
  const xhr = new XMLHttpRequest(); // request
  xhr.open("POST", "/api/songs"); // endpoint
  xhr.setRequestHeader("Authorization", "Bearer " + token); // auth
  $("progress").hidden = false; $("bar").style.width = "0"; msg.textContent = `Uploading ${file.name}…`; // UI
  xhr.upload.onprogress = (e) => { if (e.lengthComputable) $("bar").style.width = (100 * e.loaded / e.total) + "%"; }; // progress
  xhr.onload = async () => { // done
    $("progress").hidden = true; // hide bar
    if (xhr.status === 201) { msg.textContent = `Added ${file.name}. Pick a record for it below.`; await load(); } // ok
    else if (xhr.status === 401) signOut("That token was not accepted."); // bad token
    else { let err = xhr.statusText; try { err = JSON.parse(xhr.responseText).error; } catch {} msg.textContent = "Upload failed: " + err; } // error
  };
  xhr.onerror = () => { $("progress").hidden = true; msg.textContent = "Upload failed: network error."; }; // offline
  xhr.send(form); // go
}

function signOut(reason = "") { // back to the token form
  token = ""; store(false, ""); // forget
  $("app").hidden = true; $("login").hidden = false; // show login
  $("login-error").hidden = !reason; $("login-error").textContent = reason; // message
}

async function signIn(t) { // try a token
  token = t; // use it
  try { await load(); } catch { return; } // invalid: signOut already showed the form
  store(false, t); // remember
  $("login").hidden = true; $("app").hidden = false; // show app
}

$("login-form").addEventListener("submit", (e) => { e.preventDefault(); signIn($("token").value.trim()); }); // login
$("logout").addEventListener("click", () => signOut()); // logout
for (const r of document.querySelectorAll('input[name="control"]')) r.addEventListener("change", () => r.checked && setControl(r.value)); // toggle
$("file").addEventListener("change", (e) => { if (e.target.files[0]) upload(e.target.files[0]); e.target.value = ""; }); // picker
const drop = $("drop"); // drop zone
drop.addEventListener("dragover", (e) => { e.preventDefault(); drop.classList.add("over"); }); // hover
drop.addEventListener("dragleave", () => drop.classList.remove("over")); // leave
drop.addEventListener("drop", (e) => { e.preventDefault(); drop.classList.remove("over"); if (e.dataTransfer.files[0]) upload(e.dataTransfer.files[0]); }); // dropped

const saved = store(true); // remembered token
if (saved) signIn(saved); else signOut(); // start
setInterval(() => { if (token) load().catch(() => {}); }, 60000); // refresh the player status every minute
