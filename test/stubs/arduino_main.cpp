// arduino_main.cpp - The main() the Arduino core normally supplies.
//
// src/main.cpp defines setup() and loop() and no main(), because the ESP32 core
// provides one that calls them. To LINK the firmware on a PC something has to
// stand in, or every link ends in "undefined reference to `main'" and the real
// undefined references are never reached.
//
// setup() is called so it is not dead-stripped. loop() is referenced but not
// called: in POWER_MODE 1 its body is compiled out, and calling it would spin.
// Nothing here runs during the test -- the binary is built and thrown away.

void setup();
void loop();

int main() {
  setup();
  if (false) loop();   // referenced, never entered
  return 0;
}
