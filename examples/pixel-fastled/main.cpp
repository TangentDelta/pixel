#include <Arduino.h>
#include "fastled_handler.h"
#include "pixel.h"

#define NUM_LEDS 256
#define LED_PIN 2

FastLEDHandler<LED_PIN, NUM_LEDS> led_handler;
PIXEL pixel(led_handler);

const char default_expression[] = ":i+";
char expression_buffer[512];

void setup()
{
  strcpy(expression_buffer, default_expression);

  pixel.load_expression(expression_buffer, sizeof(default_expression));
  pixel.reset();
}

void loop()
{
  pixel.execute();
  delay(10);
}