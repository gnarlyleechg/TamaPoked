#include "save.h"
#include <Arduino.h>
#include <Preferences.h>
#include <stdlib.h>
#include <string.h>

// Every key the firmware persists. Adding one here is the whole job of adding
// it to the backup; save_test fails if a key exists in NVS and not in this list.
const SaveField SAVE_FIELDS[] = {
  // the creature
  { "init", SK_BOOL },  { "full", SK_U8 },    { "joy", SK_U8 },
  { "ene", SK_U8 },     { "hyg", SK_U8 },     { "poop", SK_U8 },
  { "wgt", SK_U8 },     { "age", SK_U32 },    { "dexn", SK_I16 },
  { "eggT2", SK_I16 },  { "crack", SK_U8 },   { "mist", SK_U8 },
  { "sleep", SK_BOOL }, { "lend", SK_U8 },    { "seen", SK_U32 },
  { "bond", SK_U8 },    { "nick", SK_STR },   { "froz", SK_BOOL },
  // individual values and training
  { "ivat", SK_U8 },    { "ivdf", SK_U8 },    { "ivsp", SK_U8 },
  { "ivhp", SK_U8 },    { "tatk", SK_U8 },    { "tdef", SK_U8 },
  { "tspe", SK_U8 },
  // moves
  { "mvs", SK_BYTES },  { "mvlv", SK_U8 },
  // flags
  { "bk", SK_BOOL },    { "shy", SK_BOOL },   { "eshy", SK_BOOL },
  { "stpk", SK_BOOL },  { "evop", SK_U8 },    { "slpa", SK_U8 },    { "rtpn", SK_BOOL },
  // the player: outlives every creature, which is exactly why it must be here
  { "tnam", SK_STR },   { "avtr", SK_U8 },    { "badg", SK_U16 },
  { "reg", SK_U8 },     { "eggR", SK_BYTES },
  { "badgX", SK_BYTES },{ "badhX", SK_BYTES },
  { "badh", SK_U16 },   { "dexreg", SK_BYTES }, { "dexsh", SK_BYTES },
  { "strk", SK_U16 },   { "bstrk", SK_U16 },  { "cday", SK_U32 },
  { "medal", SK_U16 },  { "tmedal", SK_U16 }, { "mstone", SK_U16 },
  { "ghi", SK_U16 },    { "shi", SK_U16 },    { "qhi", SK_U16 },
  // the banked creatures
  { "party", SK_BYTES }, { "box", SK_BYTES },
  // settings, so a restored device plays the way it did
  { "lang", SK_U8 },    { "snd", SK_BOOL },   { "vol", SK_U8 },
  // kids build: coins and steps
  { "coin", SK_U32 },   { "bitems", SK_BYTES }, { "stpd", SK_U16 },   { "stpday", SK_U32 }, { "stprm", SK_U16 },
  { "actd", SK_U16 },   { "actday", SK_U32 },
  // daily discoveries: the gift day and the treasure collection
  { "gday", SK_U32 },   { "trsr", SK_U32 },
};
const uint16_t SAVE_FIELD_COUNT = sizeof(SAVE_FIELDS) / sizeof(SAVE_FIELDS[0]);

#define MAX_VAL 768        // the box is the largest, at 18 records

static uint16_t crc16(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= (uint16_t)p[i] << 8;
    for (int b = 0; b < 8; b++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021)
                                                : (uint16_t)(c << 1);
  }
  return c;
}

static uint8_t widthOf(uint8_t kind) {
  switch (kind) {
    case SK_U8: case SK_I8: case SK_BOOL: return 1;
    case SK_U16: case SK_I16: return 2;
    case SK_U32: return 4;
    default: return 0;               // variable
  }
}

// Reads one field out of NVS. Returns its length, -1 if the key is absent
// (normal for optional values on a fresh save), or -2 if a present value cannot
// be read completely. Export must not turn the latter into a missing field.
static int readField(Preferences &p, const SaveField &f, uint8_t *val) {
  if (!p.isKey(f.key)) return -1;
  switch (f.kind) {
    case SK_U8:   val[0] = p.getUChar(f.key, 0); return 1;
    case SK_I8:   val[0] = (uint8_t)p.getChar(f.key, 0); return 1;
    case SK_BOOL: val[0] = p.getBool(f.key, false) ? 1 : 0; return 1;
    case SK_U16: { uint16_t v = p.getUShort(f.key, 0); memcpy(val, &v, 2); return 2; }
    case SK_I16: { int16_t v = p.getShort(f.key, 0); memcpy(val, &v, 2); return 2; }
    case SK_U32: { uint32_t v = p.getUInt(f.key, 0); memcpy(val, &v, 4); return 4; }
    case SK_BYTES: {
      size_t n = p.getBytesLength(f.key);
      // Zero-length NVS blobs are not valid Preferences values; with a present
      // key, zero also signals a type/read error and must not look absent.
      if (!n || n > MAX_VAL) return -2;
      if (p.getBytes(f.key, val, n) != n) return -2;
      return (int)n;
    }
    case SK_STR: {
      char tmp[64] = {0};
      const size_t storedLength = p.getStringLength(f.key);
      if (!storedLength || storedLength > sizeof(tmp) ||
          p.getString(f.key, tmp, sizeof(tmp)) != storedLength)
        return -2;
      size_t n = strlen(tmp);
      memcpy(val, tmp, n);
      return (int)n;
    }
  }
  return -1;
}

static bool writeField(Preferences &p, const SaveField &f,
                       const uint8_t *val, uint16_t n) {
  switch (f.kind) {
    case SK_U8:   return n == 1 && p.putUChar(f.key, val[0]) == 1;
    case SK_I8:   return n == 1 && p.putChar(f.key, (int8_t)val[0]) == 1;
    case SK_BOOL: return n == 1 && p.putBool(f.key, val[0] != 0) == 1;
    case SK_U16:  if (n == 2) { uint16_t v; memcpy(&v, val, 2); return p.putUShort(f.key, v) == 2; } return false;
    case SK_I16:  if (n == 2) { int16_t v; memcpy(&v, val, 2); return p.putShort(f.key, v) == 2; } return false;
    case SK_U32:  if (n == 4) { uint32_t v; memcpy(&v, val, 4); return p.putUInt(f.key, v) == 4; } return false;
    case SK_BYTES: {
      // ESP32 Preferences rejects zero length blobs. After the namespace clear,
      // an empty blob is represented by an absent key, as before.
      return n ? p.putBytes(f.key, val, n) == n : true;
    }
    case SK_STR: {
      char tmp[64] = {0};
      if (n >= sizeof(tmp)) return false;
      memcpy(tmp, val, n);
      tmp[n] = 0;
      const size_t written = p.putString(f.key, tmp);
      if (n) return written == n;
      // putString returns strlen(), making a successful empty string
      // indistinguishable from an error until the stored value is read back.
      char stored[sizeof(tmp)] = {};
      p.getString(f.key, stored, sizeof(stored));
      return p.isKey(f.key) && stored[0] == 0;
    }
  }
  return false;
}

size_t saveExportSize() {
  size_t n = SAVE_HDR + 2;
  for (uint16_t i = 0; i < SAVE_FIELD_COUNT; i++)
    n += 1 + strlen(SAVE_FIELDS[i].key) + 1 + 2 + MAX_VAL / 16;
  return n + 1024;                   // the two big blobs
}

size_t saveExport(uint8_t *out, size_t cap) {
  if (cap < SAVE_HDR + 2) return 0;
  Preferences p;
  if (!p.begin("tamapoke", true)) return 0;
  size_t at = SAVE_HDR;
  uint16_t count = 0;
  uint8_t val[MAX_VAL];
  for (uint16_t i = 0; i < SAVE_FIELD_COUNT; i++) {
    const SaveField &f = SAVE_FIELDS[i];
    int n = readField(p, f, val);
    if (n == -1) continue;           // absent: nothing to back up
    if (n < 0) { p.end(); return 0; } // present but unreadable: fail the export
    size_t klen = strlen(f.key);
    if (klen > 15) continue;         // NVS keys cannot be longer anyway
    if (at + 1 + klen + 1 + 2 + (size_t)n + 2 > cap) { p.end(); return 0; }
    out[at++] = (uint8_t)klen;
    memcpy(out + at, f.key, klen); at += klen;
    out[at++] = f.kind;
    out[at++] = (uint8_t)(n & 0xFF);
    out[at++] = (uint8_t)(n >> 8);
    memcpy(out + at, val, (size_t)n); at += (size_t)n;
    count++;
  }
  p.end();
  out[0] = SAVE_MAGIC0; out[1] = SAVE_MAGIC1;
  out[2] = SAVE_MAGIC2; out[3] = SAVE_MAGIC3;
  out[4] = SAVE_VERSION;
  out[5] = (uint8_t)(count & 0xFF);
  out[6] = (uint8_t)(count >> 8);
  out[7] = 0;
  uint16_t c = crc16(out, at);
  out[at++] = (uint8_t)(c & 0xFF);
  out[at++] = (uint8_t)(c >> 8);
  return at;
}

// Looks a key up in the table. An unknown key is skipped rather than trusted:
// the kind on the wire decides nothing, the table does.
static const SaveField *fieldFor(const char *key, uint8_t kind) {
  for (uint16_t i = 0; i < SAVE_FIELD_COUNT; i++)
    if (SAVE_FIELDS[i].kind == kind && !strcmp(SAVE_FIELDS[i].key, key))
      return &SAVE_FIELDS[i];
  return nullptr;
}

static const SaveField *fieldForKey(const uint8_t *key, uint8_t keyLength) {
  for (uint16_t i = 0; i < SAVE_FIELD_COUNT; i++) {
    const char *known = SAVE_FIELDS[i].key;
    if (strlen(known) == keyLength && !memcmp(known, key, keyLength))
      return &SAVE_FIELDS[i];
  }
  return nullptr;
}

static bool validKnownValue(const SaveField &field, const uint8_t *value,
                            uint16_t length) {
  if (field.kind == SK_STR) {
    // Preferences stores a terminating NUL in a fixed 64-byte buffer in the
    // game. Reject values that would be truncated or contain an early NUL.
    return length < 64 && !memchr(value, 0, length);
  }
  if (field.kind == SK_BOOL) return length == 1 && value[0] <= 1;
  return true;
}

static bool applyBlob(const uint8_t *in, size_t n) {
  Preferences p;
  if (!p.begin("tamapoke", false)) return false;
  if (!p.clear()) { p.end(); return false; }

  bool ok = true;
  size_t at = SAVE_HDR;
  while (at + 4 <= n - 2) {
    uint8_t klen = in[at];
    char key[16] = {0};
    memcpy(key, in + at + 1, klen);
    size_t vat = at + 1 + klen;
    uint8_t kind = in[vat];
    uint16_t vlen = (uint16_t)in[vat + 1] | ((uint16_t)in[vat + 2] << 8);
    const SaveField *f = fieldFor(key, kind);
    if (f && !writeField(p, *f, in + vat + 3, vlen)) ok = false;
    at = vat + 3 + vlen;
  }
  p.end();
  return ok;
}

bool saveImport(const uint8_t *in, size_t n) {
  if (n < SAVE_HDR + 2) return false;
  if (in[0] != SAVE_MAGIC0 || in[1] != SAVE_MAGIC1 ||
      in[2] != SAVE_MAGIC2 || in[3] != SAVE_MAGIC3) return false;
  if (in[4] != SAVE_VERSION) return false;
  uint16_t count = (uint16_t)in[5] | ((uint16_t)in[6] << 8);
  uint16_t want = (uint16_t)in[n - 2] | ((uint16_t)in[n - 1] << 8);
  if (crc16(in, n - 2) != want) return false;

  // PASS ONE: walk the whole thing and prove it parses. Nothing is written
  // yet -- a restore that fell over halfway would leave a save that is neither
  // the old one nor the new one, which is the one outcome worse than no backup.
  size_t at = SAVE_HDR;
  uint16_t seen = 0;
  bool seenKnown[SAVE_FIELD_COUNT] = {};
  while (at + 4 <= n - 2) {
    uint8_t klen = in[at];
    if (!klen || klen > 15 || at + 1 + klen + 3 > n - 2) return false;
    size_t vat = at + 1 + klen;
    uint8_t kind = in[vat];
    uint16_t vlen = (uint16_t)in[vat + 1] | ((uint16_t)in[vat + 2] << 8);
    if (vlen > MAX_VAL) return false;
    if (vat + 3 + vlen > n - 2) return false;
    uint8_t w = widthOf(kind);
    if (w && vlen != w) return false;          // a scalar of the wrong width
    const SaveField *known = fieldForKey(in + at + 1, klen);
    if (known) {
      const size_t fieldIndex = (size_t)(known - SAVE_FIELDS);
      if (seenKnown[fieldIndex]) return false;  // duplicate records are ambiguous
      seenKnown[fieldIndex] = true;
      if (kind != known->kind ||
          !validKnownValue(*known, in + vat + 3, vlen))
        return false;                          // known fields must be well-formed
    }
    at = vat + 3 + vlen;
    seen++;
  }
  if (at != n - 2 || seen != count) return false;

  // Keep a serialized copy of the live save so a reported NVS write failure can
  // restore it instead of leaving a half-imported mixture in the namespace.
  const size_t rollbackCap = saveExportSize();
  uint8_t *rollback = (uint8_t *)malloc(rollbackCap);
  if (!rollback) return false;
  const size_t rollbackN = saveExport(rollback, rollbackCap);
  if (!rollbackN) { free(rollback); return false; }

  const bool imported = applyBlob(in, n);
  if (imported) { free(rollback); return true; }
  applyBlob(rollback, rollbackN);
  free(rollback);
  return false;
}
