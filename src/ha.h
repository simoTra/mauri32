#pragma once

// Integrazione con Home Assistant via MQTT (discovery automatica)
namespace ha {

void begin();
void loop();
void stateChanged();  // ripubblica lo stato alla prossima occasione
bool connected();

}  // namespace ha
