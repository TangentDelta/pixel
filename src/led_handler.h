#pragma once

class LEDHandler
{
public:
    virtual void set_led(int led_index, int led_color) = 0;
    virtual void show();
    virtual ~LEDHandler() = default;
    virtual unsigned int get_led_count();
};