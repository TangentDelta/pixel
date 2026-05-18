#pragma once

#include "led_handler.h"
#include <FastLED.h>

template<uint8_t DATA_PIN, int NUM_LEDS>
class FastLEDHandler : public LEDHandler
{
private:
    CRGB leds[NUM_LEDS];
public:
    FastLEDHandler()
    {
        FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
        FastLED.setBrightness(16);
    }

    void set_led(int index, int color) override
    {
        if(index >= 0 && index < NUM_LEDS)
        {
            leds[index] = color;
        }
    }

    void show() override
    {
        FastLED.show();
    }

    void clear()
    {
        FastLED.clear();
    }

    unsigned int get_led_count()
    {
        return NUM_LEDS;
    }
};