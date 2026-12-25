#include <Arduino.h>

#include "app/app_controller.h"

static otn::AppController g_app;

void setup() {
  g_app.begin();
}

void loop() {
  g_app.loop();
}
