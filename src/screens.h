#pragma once
#include <Arduino.h>

namespace screens {

// Dati ricevuti da Home Assistant (testo UTF-8 / JSON)
void setInfo(const char *text);
void setCalendar(const char *json);  // [{"when":"oggi 18:30","title":"Dentista"}, ...]
void setAlert(const char *json);     // {"text":"...","color":"#ff0000","duration":10,"blink":false}

bool hasCalendar();
bool alertActive();

void drawClock();
void drawCalendar();
void drawAlert();
void drawText(const String &line1, const String &line2);  // messaggi di sistema (IP, WiFi...)

}  // namespace screens
