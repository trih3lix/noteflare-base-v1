// Saved looks (presets): 8 slots plus the built-in default look (slot 0).
// Recall from the page, serial ("look 3") or Program Change 9-16 on the control channel.
// Recalling needs no PIN (like Blackout); saving, renaming and clearing do. The look keys are in src/presets.*.
#pragma once
#include "src/presets.h"

Preferences looksPrefs;
String defaultLook;                       // the look before any saved settings, captured in setup()
String lookNames[nf::LOOK_SLOTS + 1];     // [0] unused
bool   lookUsed[nf::LOOK_SLOTS + 1];

String lookText() {   // the current look as "key=value" lines
  String s;
  for (int i = 0; i < nf::LOOK_KEY_COUNT; i++) {
    const Field *f = findField(nf::LOOK_KEYS[i]);
    if (f) s += String(f->key) + "=" + fieldValueText(*f, false) + "\n";
  }
  return s;
}

void captureDefaultLook() { defaultLook = lookText(); }   // call before loadSettings()

void loadLooks() {
  looksPrefs.begin("looks", true);
  for (int i = 1; i <= nf::LOOK_SLOTS; i++) {
    char k[4];
    snprintf(k, sizeof k, "t%d", i);
    lookUsed[i] = looksPrefs.isKey(k);
    snprintf(k, sizeof k, "n%d", i);
    String n = lookUsed[i] ? looksPrefs.getString(k) : "";
    lookNames[i] = nf::lookNameOk(n.c_str(), n.length()) ? n : (lookUsed[i] ? "Look " + String(i) : "");
  }
  looksPrefs.end();
}

struct LookPairs { std::vector<String> keys, values; };
void addLookPair(const char *k, size_t kl, const char *v, size_t vl, void *ctx) {
  LookPairs *p = (LookPairs *)ctx;
  p->keys.push_back(String(k).substring(0, kl));
  p->values.push_back(String(v).substring(0, vl));
}

// Applies a look; slot 0 = the default look. Returns false if the slot is empty or out of range.
bool recallLook(int slot) {
  if (slot < 0 || slot > nf::LOOK_SLOTS || (slot && !lookUsed[slot])) return false;
  String text = defaultLook;
  if (slot) {
    char k[4];
    snprintf(k, sizeof k, "t%d", slot);
    looksPrefs.begin("looks", true);
    text = looksPrefs.getString(k);
    looksPrefs.end();
  }
  LookPairs p;
  nf::forEachLookPair(text.c_str(), text.length(), addLookPair, &p);
  bool restart;
  applySettings(p.keys.data(), p.values.data(), p.keys.size(), restart);   // checks every value; saved 2 s later
  cfgRev++;   // the page reloads its settings
  changed = true;
  ledsDirty = true;
  return true;
}

bool saveLook(int slot, const String &name) {
  if (slot < 1 || slot > nf::LOOK_SLOTS || !nf::lookNameOk(name.c_str(), name.length())) return false;
  char t[4], n[4];
  snprintf(t, sizeof t, "t%d", slot);
  snprintf(n, sizeof n, "n%d", slot);
  looksPrefs.begin("looks", false);
  looksPrefs.putString(t, lookText());
  looksPrefs.putString(n, name);
  looksPrefs.end();
  lookUsed[slot] = true;
  lookNames[slot] = name;
  return true;
}

void clearLook(int slot) {
  if (slot < 1 || slot > nf::LOOK_SLOTS) return;
  char t[4], n[4];
  snprintf(t, sizeof t, "t%d", slot);
  snprintf(n, sizeof n, "n%d", slot);
  looksPrefs.begin("looks", false);
  looksPrefs.remove(t);
  looksPrefs.remove(n);
  looksPrefs.end();
  lookUsed[slot] = false;
  lookNames[slot] = "";
}

String looksJson() {
  String s = "[";
  for (int i = 1; i <= nf::LOOK_SLOTS; i++) {
    if (i > 1) s += ",";
    s += "{\"slot\":" + String(i) + ",\"name\":\"" + jsonEscape(lookNames[i]) + "\",\"used\":" + (lookUsed[i] ? "true" : "false") + "}";
  }
  return s + "]";
}

// POST /api/look  action=recall|save|clear  slot=0-8  name=...
void handleLookPost() {
  String action = web.arg("action");
  int slot = web.arg("slot").toInt();
  if (action == "recall" && slot >= 1) {   // a saved look: no PIN, like Blackout
    if (!postOk()) return;
  } else if (!pinOk()) {
    return;
  }
  bool ok;
  if (action == "recall") ok = recallLook(slot);
  else if (action == "save") ok = saveLook(slot, web.arg("name"));
  else if (action == "clear") { clearLook(slot); ok = slot >= 1 && slot <= nf::LOOK_SLOTS; }
  else ok = false;
  if (!ok) return (void)refuse(action == "save" ? "Name the look (1 to 16 characters) and pick slot 1 to 8" : "No look in that slot");
  sendJson("{\"looks\":" + looksJson() + "}");
}

void setupLooks() {
  loadLooks();
  onApiGet("/api/looks", [] { sendJson("{\"looks\":" + looksJson() + "}"); });
  web.on("/api/look", HTTP_POST, handleLookPost);
}
