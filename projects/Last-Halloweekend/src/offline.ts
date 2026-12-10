import { makeAPI, type GameStore } from "../server/api-core";
import { GameError } from "../server/engine";
import type { Room } from "../shared/types";

export const offline = location.protocol === "file:" ||
  new URLSearchParams(location.search).get("mode") === "offline" ||
  document.documentElement.dataset.edition === "offline";

const volatile = new Map<string, string>();
const prefix = offline ? "halloweekend-local:" : "";
export const storage = {
  get(key: string) {
    const name = prefix + key;
    if (volatile.has(name)) return volatile.get(name)!;
    try { return localStorage.getItem(name); } catch { return null; }
  },
  set(key: string, value: string) {
    const name = prefix + key;
    volatile.set(name, value);
    try { localStorage.setItem(name, value); } catch { /* current page still works */ }
  },
  remove(key: string) {
    const name = prefix + key;
    volatile.delete(name);
    try { localStorage.removeItem(name); } catch { /* current page still works */ }
  },
};
type RoomData = { rooms: Record<string, Room>; keys: Record<string, string> };
function db(): RoomData {
  try {
    const data = JSON.parse(storage.get("rooms") ?? "null");
    if (data?.rooms && data?.keys) return data;
  } catch { /* tolerate a broken local save */ }
  return { rooms: {}, keys: {} };
}
function persist(data: RoomData) {
  const valid = Object.entries(data.rooms).filter(([, r]) => r.expiresAt > Date.now())
    .sort(([, a], [, b]) => b.lastActivity - a.lastActivity).slice(0, 8);
  data.rooms = Object.fromEntries(valid);
  data.keys = Object.fromEntries(Object.entries(data.keys).filter(([, code]) => Object.hasOwn(data.rooms, code)));
  storage.set("rooms", JSON.stringify(data));
}
export const offlineStore: GameStore = {
  async create(room, key) {
    const data = db();
    const found = data.rooms[data.keys[key]];
    if (found && found.expiresAt > Date.now()) return found;
    if (Object.hasOwn(data.rooms, room.code)) throw Object.assign(new Error("Duplicate room code"), { code: "23505" });
    data.rooms[room.code] = room; data.keys[key] = room.code; persist(data);
    return room;
  },
  async transact(code, fn) {
    const data = db();
    const room = data.rooms[code];
    if (!room || room.expiresAt <= Date.now()) throw new GameError("Room not found in this browser. Check the room code.", 404);
    const before = JSON.stringify(room);
    const result = fn(room); // Errors leave local state unchanged.
    if (JSON.stringify(room) !== before) { room.version++; persist(data); }
    return result;
  },
};

function randomUUID() {
  const bytes = crypto.getRandomValues(new Uint8Array(16));
  bytes[6] = bytes[6] & 15 | 64;
  bytes[8] = bytes[8] & 63 | 128;
  const hex = Array.from(bytes, (byte) => byte.toString(16).padStart(2, "0")).join("");
  return [hex.slice(0, 8), hex.slice(8, 12), hex.slice(12, 16), hex.slice(16, 20), hex.slice(20)].join("-");
}
const localAPI = makeAPI(offlineStore, {
  async hash(value) {
    // Offline storage belongs to this page; no secret is sent to another device.
    if (!crypto.subtle) return value;
    const bytes = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(value));
    return Array.from(new Uint8Array(bytes), (byte) => byte.toString(16).padStart(2, "0")).join("");
  },
  randomBytes: (length) => crypto.getRandomValues(new Uint8Array(length)),
  randomUUID,
});
export function localRequest(body: Record<string, unknown>, token: string) {
  return localAPI(new Request("https://halloweekend.invalid/local", {
    method: "POST",
    headers: { "Content-Type": "application/json", Authorization: "Bearer " + token },
    body: JSON.stringify(body),
  }));
}
