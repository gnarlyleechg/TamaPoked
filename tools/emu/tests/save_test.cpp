// The save backup. A run is weeks of real time, so the thing that matters is
// not that export/import runs -- it is that NOTHING is quietly left out, and
// that a bad blob cannot destroy the save it was meant to protect.
//
// The completeness check at the bottom is the important one: it compares the
// backup's field table against the keys the firmware ACTUALLY wrote, so adding
// a field and forgetting the backup fails here instead of silently dropping it
// from every player's export.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "save.h"
#include <cstdio>
#include <set>
#include <string>
uint32_t g_seed=7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false; bool wasPressed=false;
uint32_t millis(){return 0;} void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void sfxPlay(uint8_t){}
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}

static uint16_t testCrc16(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= (uint16_t)p[i] << 8;
    for (int b = 0; b < 8; b++)
      c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
  }
  return c;
}

static void refreshTestCrc(std::vector<uint8_t> &blob) {
  uint16_t crc = testCrc16(blob.data(), blob.size() - 2);
  blob[blob.size() - 2] = (uint8_t)crc;
  blob[blob.size() - 1] = (uint8_t)(crc >> 8);
}

static std::vector<uint8_t> oneFieldBackup(const char *key, uint8_t kind,
                                           const std::vector<uint8_t> &value) {
  std::vector<uint8_t> blob(SAVE_HDR, 0);
  blob[0] = SAVE_MAGIC0; blob[1] = SAVE_MAGIC1;
  blob[2] = SAVE_MAGIC2; blob[3] = SAVE_MAGIC3;
  blob[4] = SAVE_VERSION; blob[5] = 1;
  size_t keyLength = strlen(key);
  blob.push_back((uint8_t)keyLength);
  blob.insert(blob.end(), key, key + keyLength);
  blob.push_back(kind);
  blob.push_back((uint8_t)value.size());
  blob.push_back((uint8_t)(value.size() >> 8));
  blob.insert(blob.end(), value.begin(), value.end());
  blob.push_back(0); blob.push_back(0);
  refreshTestCrc(blob);
  return blob;
}

int main(){
  // --- a save worth losing: a raised creature, a full party, a filled box,
  // both ladders, a Pokedex with holes in it, a named trainer
  Pet pet;
  pet.begin();
  pet.dbgHatchAs(6,true);
  pet.ageMinutes = 72UL*MINUTES_PER_LEVEL;
  pet.ivAtk=31; pet.ivDef=7; pet.ivSpe=22; pet.ivHp=19;
  pet.trAtk=64; pet.trDef=31; pet.trSpe=90;
  pet.relearnFromLevel();
  while (pet.hasLearnOffer()) pet.declineLearn();
  pet.rename("SCORCH");
  pet.avatar = 6;        // past the old four, so a stale & 3 mask would break it
  pet.badges = 0x00BF; pet.badgesHard = 0x000A;
  pet.streak = 12; pet.bestStreak = 19; pet.totalMedals = 41;
  pet.gameHi = 33; pet.strHi = 21; pet.spdHi = 9;
  pet.battleItems[BI_POTION] = 4;
  pet.battleItems[BI_SUPER_POTION] = 2;
  pet.battleItems[BI_FULL_HEAL] = 1;
  pet.bond = 77; pet.careMistakes = 2; pet.weight = 55;
  pet.dexReg[0] = 0x5A; pet.dexReg[9] = 0xC3; pet.dexShinyReg[3] = 0x11;
  for (int i=0;i<PARTY_SLOTS;i++){ PartyMon m; m.dex=20+i*7; m.level=40+i;
    m.ivAtk=m.ivDef=m.ivSpe=m.ivHp=20+i; m.shiny=(i==2);
    snprintf(m.nick,sizeof(m.nick),"P%d",i);
    m.moves[0]=1+i; m.moves[1]=9; party.replaceAt(i,m); }
  for (int i=0;i<BOX_SLOTS;i++){ PartyMon m; m.dex=1+i*3; m.level=10+i;
    m.ivAtk=m.ivDef=m.ivSpe=m.ivHp=11; party.box[i]=m; }
  party.boxSave();
  // renameTrainer() persists, and save() writes every field -- so this is also
  // what commits everything set above. save() itself is private on purpose.
  pet.renameTrainer("DYLAN");

  // --- COMPLETENESS. Everything the firmware stored must be in the table.
  // This is what stops the backup rotting: add a key to pet.cpp and forget
  // save.cpp, and this fails instead of quietly dropping it from every export.
  //
  // It runs HERE, against the store the firmware just wrote -- not after a
  // restore. After an import the store only holds what the backup put back, so
  // a forgotten key would be missing from both sides and the check would pass
  // itself. It did exactly that until this was moved.
  {
    std::set<std::string> inTable;
    for (uint16_t i=0;i<SAVE_FIELD_COUNT;i++) inTable.insert(SAVE_FIELDS[i].key);
    int missing = 0;
    for (auto &kv : nvs()) {
      if (inTable.count(kv.first)) continue;
      printf("      key '%s' is stored but NOT backed up\n", kv.first.c_str());
      missing++;
    }
    ck(missing==0, "every key the firmware writes is in the backup table");
    ck(inTable.size()==SAVE_FIELD_COUNT, "and the table has no duplicates");
  }

  static uint8_t buf[2048];
  size_t n = saveExport(buf, sizeof(buf));
  ck(n > 0, "a save exports");
  ck(n < sizeof(buf), "and fits a sensible buffer");
  printf("      (%u bytes)\n", (unsigned)n);

  // A present but unreadable oversized blob is corruption, not an absent
  // optional key. Export must fail instead of making a plausible incomplete
  // backup that would later erase the original field during restore.
  {
    NvsStore beforeOversizedBlob = nvs();
    nvs()["party"] = std::vector<uint8_t>(1024, 0xA5);
    uint8_t incomplete[2048];
    ck(saveExport(incomplete, sizeof(incomplete)) == 0,
       "export rejects a stored blob that exceeds its read buffer");
    nvs() = beforeOversizedBlob;
  }
  {
    NvsStore beforeOversizedString = nvs();
    nvs()["nick"] = std::vector<uint8_t>(80, 'N');
    nvs()["nick"].push_back(0);
    uint8_t incomplete[2048];
    ck(saveExport(incomplete, sizeof(incomplete)) == 0,
       "export rejects a stored string that exceeds its read buffer");
    nvs() = beforeOversizedString;
  }

  // --- a mangled blob must never be applied
  {
    std::vector<uint8_t> t(buf, buf+n);
    t[0] = 'X';
    ck(!saveImport(t.data(), t.size()), "a blob with the wrong magic is refused");
    t = std::vector<uint8_t>(buf, buf+n);
    t[4] = SAVE_VERSION + 9;
    ck(!saveImport(t.data(), t.size()), "and one from a future version");
    t = std::vector<uint8_t>(buf, buf+n);
    t[SAVE_HDR + 3] ^= 0xFF;                   // flip a byte in the middle
    ck(!saveImport(t.data(), t.size()), "a single flipped byte fails the checksum");
    t = std::vector<uint8_t>(buf, buf+n-1);    // chopped short
    ck(!saveImport(t.data(), t.size()), "and a truncated blob is refused");
    ck(!saveImport(buf, 3), "as is one too short to hold a header");
    // and none of that touched the live save
    ck(nvs().count("party") == 1, "a refused import leaves the save alone");
  }

  // A known key with a forged type must be rejected during validation. If it
  // is treated like an unknown extension, import clears NVS and silently drops
  // that field from an otherwise checksum-valid backup.
  {
    std::vector<uint8_t> wrongKind(buf, buf+n);
    bool changedNick = false;
    size_t at = SAVE_HDR;
    while (at + 4 <= wrongKind.size() - 2) {
      uint8_t klen = wrongKind[at];
      size_t vat = at + 1 + klen;
      uint16_t vlen = (uint16_t)wrongKind[vat + 1] |
                      ((uint16_t)wrongKind[vat + 2] << 8);
      if (klen == 4 && !memcmp(wrongKind.data() + at + 1, "nick", 4)) {
        wrongKind[vat] = SK_BYTES;
        changedNick = true;
        break;
      }
      at = vat + 3 + vlen;
    }
    refreshTestCrc(wrongKind);
    NvsStore beforeWrongKind = nvs();
    ck(changedNick, "the fixture locates the saved nickname field");
    ck(!saveImport(wrongKind.data(), wrongKind.size()),
       "a known save key with the wrong type is rejected");
    ck(nvs() == beforeWrongKind,
       "rejecting a known key type mismatch leaves NVS untouched");

    std::vector<uint8_t> invalidBool = oneFieldBackup("init", SK_BOOL, {2});
    ck(!saveImport(invalidBool.data(), invalidBool.size()),
       "a boolean value outside zero or one is rejected");
    ck(nvs() == beforeWrongKind,
       "rejecting a malformed boolean leaves NVS untouched");

    std::vector<uint8_t> duplicateKnown = oneFieldBackup("init", SK_BOOL, {0});
    duplicateKnown.resize(duplicateKnown.size() - 2);
    std::vector<uint8_t> duplicateRecord = oneFieldBackup("init", SK_BOOL, {1});
    duplicateKnown.insert(duplicateKnown.end(), duplicateRecord.begin() + SAVE_HDR,
                          duplicateRecord.end() - 2);
    duplicateKnown[5] = 2;
    duplicateKnown.push_back(0); duplicateKnown.push_back(0);
    refreshTestCrc(duplicateKnown);
    ck(!saveImport(duplicateKnown.data(), duplicateKnown.size()),
       "duplicate records for a known save key are rejected");
    ck(nvs() == beforeWrongKind,
       "rejecting duplicate known keys leaves NVS untouched");
  }

  // --- the real thing: wipe everything, restore, and compare
  pet.factoryReset();
  ck(nvs().empty() || nvs().count("party")==0, "the wipe really emptied NVS");
  ck(saveImport(buf, n), "the backup imports");

  Pet p2; Party q2;
  p2.begin(); q2.begin();
  ck(p2.speciesId==6 && p2.shiny, "the creature is back, shiny and all");
  ck(p2.ageMinutes==72UL*MINUTES_PER_LEVEL, "at the age it was");
  ck(p2.ivAtk==31 && p2.ivDef==7 && p2.ivSpe==22 && p2.ivHp==19, "with its IVs");
  ck(p2.trAtk==64 && p2.trDef==31 && p2.trSpe==90, "and its training");
  ck(!strcmp(p2.trainerName,"DYLAN"), "the trainer name survives");
  ck(!strcmp(p2.nick,"SCORCH"), "so does the nickname");
  ck(p2.avatar==6, "and the avatar, including one past the original four");
  ck(p2.badges==0x00BF && p2.badgesHard==0x000A, "both badge ladders");
  ck(p2.streak==12 && p2.bestStreak==19 && p2.totalMedals==41, "streak and medals");
  ck(p2.gameHi==33 && p2.strHi==21 && p2.spdHi==9, "every minigame record");
  ck(p2.battleItems[BI_POTION] == 4 && p2.battleItems[BI_SUPER_POTION] == 2 &&
     p2.battleItems[BI_FULL_HEAL] == 1, "battle item inventory survives export and restore");
  ck(p2.bond==77 && p2.careMistakes==2 && p2.weight==55, "bond, mistakes, weight");
  // A superset, not an equality: begin() re-registers the LIVE species on every
  // load (pet.cpp:1011, seeding the dex for saves older than it existed), so
  // Charizard's bit is set on top of whatever was restored. What the backup
  // owes us is that no bit is LOST.
  ck((p2.dexReg[0] & 0x5A)==0x5A && p2.dexReg[9]==0xC3 &&
     (p2.dexShinyReg[3] & 0x11)==0x11, "the Pokedex, holes and all");
  ck((p2.dexReg[0] & ~0x5A) == 0x20,
     "and the only extra bit is the live creature re-registering itself");
  bool moves = true;
  for (int i=0;i<MOVE_SLOTS;i++) if (p2.moves[i]!=pet.moves[i]) moves=false;
  ck(moves, "and the moveset");

  ck(q2.count()==PARTY_SLOTS, "the whole party is back");
  bool party_ok = true;
  for (int i=0;i<PARTY_SLOTS;i++){
    const PartyMon &m = q2.slots[i];
    if (m.dex != 20+i*7 || m.level != 40+i) party_ok = false;
    if (m.moves[0] != 1+i || m.moves[1] != 9) party_ok = false;
    char want[8]; snprintf(want,sizeof(want),"P%d",i);
    if (strcmp(m.nick, want)) party_ok = false;
  }
  ck(party_ok, "with every level, moveset and nickname");
  ck(q2.slots[2].shiny, "and a banked shiny is still shiny");
  ck(q2.boxCount()==BOX_SLOTS, "the box comes back full");
  ck(q2.box[7].dex==1+7*3 && q2.box[7].level==17, "with the right creatures in it");

  // A successful empty string write reports the same zero byte count as a
  // failed Preferences write, so the importer must confirm it by readback.
  {
    Preferences prefs;
    prefs.begin("tamapoke", false);
    prefs.putString("nick", "");
    prefs.end();
    uint8_t emptyStringSave[2048];
    size_t emptyStringN = saveExport(emptyStringSave, sizeof(emptyStringSave));
    prefs.begin("tamapoke", false);
    prefs.putString("nick", "TEMP");
    prefs.end();
    ck(emptyStringN && saveImport(emptyStringSave, emptyStringN),
       "an empty saved string imports successfully");
    Pet emptyNick; emptyNick.begin();
    ck(emptyNick.nick[0] == 0, "the empty string value survives the import");
    ck(saveImport(buf, n), "the original save is restored after the empty-string check");
    nvsFailNextWriteTo("nick");
    ck(!saveImport(emptyStringSave, emptyStringN), "a failed empty-string write rejects the import");
    Pet restoredNick; restoredNick.begin();
    ck(!strcmp(restoredNick.nick, "SCORCH"),
       "a failed empty-string write restores the previous nickname");
  }

  // --- a restore must not leave anything of whatever was there before
  {
    Pet p3; p3.begin();
    p3.badges = 0xFFFF;
    p3.coins = 77;
    p3.renameTrainer("GHOST");
    nvsFailNextWriteTo("coin");
    ck(!saveImport(buf, n), "a failed NVS write rejects an incomplete import");
    Pet afterFailure; afterFailure.begin();
    ck(!strcmp(afterFailure.trainerName,"GHOST") && afterFailure.badges==0xFFFF &&
       afterFailure.coins==77,
       "a failed import restores the complete save that was present before it");
    ck(saveImport(buf, n), "a second restore over a different save");
    Pet p4; p4.begin();
    ck(!strcmp(p4.trainerName,"DYLAN") && p4.badges==0x00BF,
       "overwrites it rather than merging with it");
  }

  // A save written before the battle bag existed has no bitems key. Loading it
  // must start with an empty bag, not stale RAM left by a previous save.
  nvs().erase("bitems");
  Pet legacy; legacy.battleItems[BI_POTION] = 9; legacy.begin();
  ck(legacy.battleItems[BI_POTION] == 0 && legacy.battleItems[BI_SUPER_POTION] == 0 &&
     legacy.battleItems[BI_FULL_HEAL] == 0, "legacy saves without battle items load an empty bag");

  printf("%s\n", bad?"FAILURES":"all good");
  return bad?1:0;
}
