#include "screens.h"

#include <ArduinoJson.h>
#include <time.h>

#include "canvas.h"

namespace screens {

static const uint16_t WHITE = Canvas::color(0xFFFFFF);
static const uint16_t ACCENT = Canvas::color(0xFF7A2F);
static const uint16_t DIM = Canvas::color(0x6A7FA8);
static const uint16_t INFO = Canvas::color(0xFFC040);

static String info;
static struct Event { String when, title; } events[2];
static int eventCount = 0;
static struct {
  String text;
  uint16_t color;
  uint32_t until;
  bool blink;
} alert;

// Il font di Adafruit GFX è CP437: converte le lettere accentate italiane
// e il simbolo dei gradi; scarta gli altri caratteri non ASCII (emoji ecc.)
static String toPanel(const char *s) {
  String out;
  for (const uint8_t *p = (const uint8_t *)s; *p;) {
    uint8_t c = *p;
    if (c < 0x80) {
      out += char(c);
      p++;
      continue;
    }
    if ((c & 0xE0) == 0xC0 && p[1]) {
      uint16_t cp = ((c & 0x1F) << 6) | (p[1] & 0x3F);
      p += 2;
      char m = 0;
      switch (cp) {
        case 0xE0: m = 0x85; break;  // à
        case 0xE1: m = 0xA0; break;  // á
        case 0xE8: m = 0x8A; break;  // è
        case 0xE9: m = 0x82; break;  // é
        case 0xEC: m = 0x8D; break;  // ì
        case 0xED: m = 0xA1; break;  // í
        case 0xF2: m = 0x95; break;  // ò
        case 0xF3: m = 0xA2; break;  // ó
        case 0xF9: m = 0x97; break;  // ù
        case 0xFA: m = 0xA3; break;  // ú
        case 0xE4: m = 0x84; break;  // ä
        case 0xF6: m = 0x94; break;  // ö
        case 0xFC: m = 0x81; break;  // ü
        case 0xE7: m = 0x87; break;  // ç
        case 0xC9: m = 0x90; break;  // É
        case 0xC0: m = 'A'; break;
        case 0xC8: m = 'E'; break;
        case 0xCC: m = 'I'; break;
        case 0xD2: m = 'O'; break;
        case 0xD9: m = 'U'; break;
        case 0xB0: m = 0xF8; break;  // °
      }
      if (m) out += m;
      continue;
    }
    // Sequenze da 3-4 byte: salta tutto il carattere
    p++;
    while ((*p & 0xC0) == 0x80) p++;
  }
  return out;
}

static uint16_t parseColor(const char *hex, uint16_t fallback) {
  if (!hex) return fallback;
  if (*hex == '#') hex++;
  return Canvas::color(strtoul(hex, nullptr, 16));
}

// Riga di testo centrata; se non ci sta scorre da destra a sinistra
static void line(const String &s, int y, uint16_t color, int size = 1) {
  int w = s.length() * 6 * size - size;
  canvas.setTextSize(size);
  canvas.setTextColor(color);
  if (w <= SCREEN_W) {
    canvas.setCursor((SCREEN_W - w) / 2, y);
    canvas.print(s);
    return;
  }
  int period = w + 20;
  int off = (millis() / (40 / size)) % period;
  canvas.setCursor(-off, y);
  canvas.print(s);
  canvas.setCursor(period - off, y);
  canvas.print(s);
}

void setInfo(const char *text) { info = toPanel(text); }

void setCalendar(const char *json) {
  JsonDocument doc;
  eventCount = 0;
  if (deserializeJson(doc, json)) return;
  for (JsonObject e : doc.as<JsonArray>()) {
    if (eventCount == 2) break;
    events[eventCount].when = toPanel(e["when"] | "");
    events[eventCount].title = toPanel(e["title"] | "");
    eventCount++;
  }
}

void setAlert(const char *json) {
  JsonDocument doc;
  if (deserializeJson(doc, json) || !(doc["text"] | "")[0]) {
    alert.until = 0;  // payload vuoto o non valido: toglie l'allarme
    return;
  }
  alert.text = toPanel(doc["text"].as<const char *>());
  alert.color = parseColor(doc["color"].as<const char *>(), Canvas::color(0xFF0000));
  alert.blink = doc["blink"] | false;
  alert.until = (millis() + (doc["duration"] | 10) * 1000UL) | 1;
}

bool hasCalendar() { return eventCount > 0; }

bool alertActive() {
  if (alert.until && int32_t(alert.until - millis()) <= 0) alert.until = 0;
  return alert.until != 0;
}

void drawClock() {
  static const char *days[] = {"dom", "lun", "mar", "mer", "gio", "ven", "sab"};
  static const char *months[] = {"gen", "feb", "mar", "apr", "mag", "giu",
                                 "lug", "ago", "set", "ott", "nov", "dic"};
  canvas.clear();
  struct tm tm;
  if (!getLocalTime(&tm, 0)) {
    line("--:--", 1, WHITE, 2);
  } else {
    char buf[16];
    // I due punti lampeggiano una volta al secondo
    snprintf(buf, sizeof(buf), tm.tm_sec % 2 ? "%02d %02d" : "%02d:%02d", tm.tm_hour, tm.tm_min);
    line(buf, 1, WHITE, 2);
    snprintf(buf, sizeof(buf), "%s %d %s", days[tm.tm_wday], tm.tm_mday, months[tm.tm_mon]);
    line(buf, 17, DIM);
  }
  line(info, 25, INFO);
}

void drawCalendar() {
  canvas.clear();
  if (eventCount == 1) {
    line(events[0].when, 6, ACCENT);
    line(events[0].title, 18, WHITE);
    return;
  }
  for (int i = 0; i < eventCount; i++) {
    line(events[i].when, i * 16, ACCENT);
    line(events[i].title, i * 16 + 8, WHITE);
  }
}

void drawAlert() {
  // Lampeggio: alterna testo colorato su nero e testo nero su colore pieno
  bool inverted = alert.blink && (millis() / 400) % 2;
  canvas.fillScreen(inverted ? alert.color : 0);
  if (!inverted) canvas.drawRect(0, 0, SCREEN_W, SCREEN_H, alert.color);
  line(alert.text, 9, inverted ? 0 : alert.color, 2);
}

void drawText(const String &line1, const String &line2) {
  canvas.clear();
  line(line1, 6, WHITE);
  line(line2, 18, WHITE);
}

}  // namespace screens
