#include "pixel.h"
#include <string.h>
#include <cstdint>
#if !defined(ESP32)
#include <cstdlib>
#endif

const uint32_t rainbow[] = {
    0x00FF0000, // Position 0: Red
    0x2AFF7F00, // Position 42: Orange
    0x55FFFF00, // Position 85: Yellow
    0x7F00FF00, // Position 127: Green
    0xAA00FFFF, // Position 170: Cyan
    0xD40000FF, // Position 212: Blue
    0xFFFF0000  // Position 255: Red (loop back)
};

// Checks if the glyph g is a digit glyph
bool is_digit(char g)
{
    return ((g >= '0') && (g <= '9')) | ((g >= 'a') && (g <= 'f')) | (g == '_');
}

// Returns the numeric value of digit glyph g
char digit_value(char g)
{
    if ((g >= '0') && (g <= '9'))
    {
        return g - '0';
    }

    // Lowercase a-f
    return g - 87;
}

// Interpolate between two character values
uint8_t char_interp(uint8_t a, uint8_t b, uint8_t t)
{
    int16_t diff = b - a;
    int16_t scaled = ((diff * t) + 128) >> 8;
    return a + scaled;
}

PIXEL::PIXEL(LEDHandler &led_handler)
    : my_led_handler(led_handler)
{
    //reset();
}

void PIXEL::push(uint32_t n)
{
    stack[sp] = n;

    // TODO: Looping the stack around may not be desirable...

    // If we're at stack cell 0, reset it back to the top
    if (sp == 0)
    {
        sp = STACK_SIZE-1;
    }

    // Decrement down to the next stack cell
    sp--;
}

uint32_t PIXEL::pull()
{
    // If the stack is empty, return a 0
    if (sp == (STACK_SIZE - 1))
    {
        return 0;
    }

    sp++;
    return stack[sp]; // Advance the stack pointer and return the value at that cell
}

void PIXEL::register_write(uint32_t addr, uint32_t n)
{
    // Quickly handle fast scratchpad registers
    if(addr < 16)
    {
        registers[addr] = n;
        return;
    }

    switch(addr)
    {
    case 0x40:  // LED count
        led_count = n & 0xff;   // LED count only goes to 256 for now...
        break;
    case 0x50:  // Sine
        sine_result = sine_table[n & 0xff];
        break;
    // 0x51 Random
    // I have no idea what writing to the random register would do...
    }
}

uint32_t PIXEL::register_read(uint32_t addr)
{
    // Quickly handle fast scratchpad registers
    if(addr < 16)
    {
        return registers[addr];
    }

    // Special engine helper register?
    switch(addr)
    {
    case 0x40:  // LED count
        return led_count;
    case 0x50:  // Sine
        return sine_result;
    case 0x51:  // Random
        #if !defined(ESP32)
            return rand();
        #else
            return random();
        #endif
    default:
        return 0;
    }

}

// Palette methods

void PIXEL::build_palette()
{
    uint32_t slot_count = pull();
    if(slot_count > STACK_SIZE)
    {
        return; // Yeah, we're not going to try building this one...
    }
    uint32_t def_a = pull();
    uint32_t def_b;

    for (int i = 0; i < slot_count; i++)
    {
        def_b = def_a;
        def_a = pull();

        uint8_t pos_a = (def_a & 0xFF000000) >> 24;
        uint8_t pos_b = (def_b & 0xFF000000) >> 24;
        uint8_t red_a = (def_a & 0x00FF0000) >> 16;
        uint8_t red_b = (def_b & 0x00FF0000) >> 16;
        uint8_t green_a = (def_a & 0x0000FF00) >> 8;
        uint8_t green_b = (def_b & 0x0000FF00) >> 8;
        uint8_t blue_a = (def_a & 0x000000FF);
        uint8_t blue_b = (def_b & 0x000000FF);

        int distance = pos_b - pos_a;

        for (int i = 0; i < distance; i++)
        {
            uint8_t t = (i * 255) / distance;
            uint8_t red_interp = char_interp(red_a, red_b, t);
            uint8_t green_interp = char_interp(green_a, green_b, t);
            uint8_t blue_interp = char_interp(blue_a, blue_b, t);
            palette[static_cast<uint8_t>(pos_a + i)] = (red_interp << 16) | (green_interp << 8) | blue_interp;
        }

        palette[pos_a] = def_a & 0x00FFFFFF;
        palette[pos_b] = def_b & 0x00FFFFFF;
    }
}

// Glyph methods

// "skip" glyph handler
// Returns true if it found a matching ")" glyph and execution can resume
// Returns false if it failed to find a matching ")" glyph and execution needs to stop
bool PIXEL::glyph_skip()
{
    char glyph;

    while (true)
    {
        gp++;

        glyph = expression[gp];
        if (glyph == '(')
        {
            skip_counter++;
        }
        else if (glyph == ')')
        {
            if (skip_counter == 0)
            {
                return true;
            }
            skip_counter--;
        }
        else if (glyph == '?')  // Acts as an "else" glyph in this mode
        {
            if(skip_counter == 0)
            {
                return true;
            }
        }
        else if (glyph == 0) // Null termination has been reached
        {
            return false; // Stop executing
        }
    }
}

void PIXEL::glyph_frame_setup_demarc()
{
    frame_setup_offset = gp;
    fso_set = true;
    push(frame_index); // Push the outer loop counter (the frame counter)
}

void PIXEL::glyph_frame_loop_demarc()
{
    frame_loop_offset = gp;
    push(frame_index); // Push the outer loop counter (the frame counter)
}

bool PIXEL::glyph_bind()
{
    // Why are you trying to bind something immediately? This won't work...
    if(gp == 0)
    {
        return true;
    }

    // Get the necessary data
    char bound_char = expression[gp-1];
    uint16_t offset = gp;

    // Find an empty slot in the dictionary to bind to
    // Or redefine the existing slot
    for(int i=0; i < BINDING_DICTIONARY_SIZE; i++)
    {
        GlyphBinding *binding = &binding_dictionary[i];
        if((binding->glyph=='\0') || (binding->glyph==bound_char))
        {
            binding->glyph = bound_char;
            binding->offset = offset;
            break;
        }
    }

    // Skip past everything to the end of the binding
    skip_counter = 0;
    while(true)
    {
        gp++;
        // Rather bold to try nesting glyph bindings, but I need to handle it.
        switch(expression[gp])
        {
        case '[':
            skip_counter++;
            break;
        case ']':
            if(skip_counter == 0)
            {
                return true;
            }
            else
            {
                skip_counter--;
            }
            break;
        case '\0':
            // Oh no it's the end of the expression
            return false;
            break;
        // I don't think there are any other cases I need to handle right now
        }
    }
}

void PIXEL::glyph_return()
{
    // Why are you trying to return when you're not even in a binding...
    if(!nested)
    {
        return;
    }

    nested = false;
    gp = rp;
}

// Bound glyph checker and handler
void PIXEL::glyph_bound()
{
    for(int i=0; i < BINDING_DICTIONARY_SIZE; i++)
    {
        GlyphBinding *binding = &binding_dictionary[i];
        // Reached the end of the dictionary? Return
        if(binding->glyph=='\0')
        {
            return;
        }
        else if(binding->glyph == expression[gp])
        {
            rp = gp;  // Set up the return offset
            nested = true;
            gp = binding->offset;   // Set GP to the offset of the bind glyph
            // This will get incremented by 1 at the end of this step!
            return; // All set
        }
    }

    // If we're here, the glyph binding dictionary is full
}

void PIXEL::reset()
{
    // Reset pointers
    gp = 0;
    sp = STACK_SIZE - 1;

    // Clear counters and indicies
    led_index = 0;
    frame_index = 0;
    frame_setup_offset = 0;
    frame_loop_offset = 0;

    frame_complete = false;

    // Construct the default rainbow palette
    for (int i = 0; i < 7; i++)
    {
        push(rainbow[i]);
    }
    push(7);
    build_palette();

    // Clear the register file
    for (int i = 0; i < 16; i++)
    {
        registers[i] = 0;
    }

    // Clear the previous palette indices
    for (int i = 0; i < 512; i++)
    {
        prev_palette_indices[i] = 0;
    }

    // Clear the glyph binding dictionary
    for(int i=0; i < BINDING_DICTIONARY_SIZE; i++)
    {
        GlyphBinding *binding = &binding_dictionary[i];
        binding->glyph = 0;
        binding->offset = 0;
    }

    // Update data from the LED handler
    led_count = my_led_handler.get_led_count();

    // Clear the LED string
    for(int i=0; i < led_count; i++)
    {
        my_led_handler.set_led(i, 0);
    }
    my_led_handler.show();
}

void PIXEL::next_loop()
{
    uint8_t palette_index = pull()&0xFF;
    my_led_handler.set_led(led_index, palette[palette_index]);
    prev_palette_indices[led_index+(((frame_index&1)^1)<<8)] = palette_index;

    led_index++;
    sp = STACK_SIZE - 1; // Clear the stack
    // Start at the inner loop offset if there are more LEDs to loop over
    if (led_index < led_count)
    {
        gp = frame_loop_offset; // Jump to the inner loop marker
    }
    else
    {
        frame_complete = true;
        led_index = 0;
        frame_index++;

        my_led_handler.show();

        // If there's no outer loop demarcation, prepare for re-entry into the inner loop
        if (!fso_set)
        {
            gp = frame_loop_offset; // Jump to the inner loop marker
        }
        else
        {
            gp = frame_setup_offset;
        }
    }
}

void PIXEL::step()
{
    char glyph = expression[gp];

    // Check if the glyph is a digit (or '_')
    if (is_digit(glyph))
    {
        if (glyph != '_') // If the glyph isn't a null digit, process it further
        {
            if (digit_flag) // If this isn't the first digit, shift the top of stack and or the new value with it
            {
                stack[sp + 1] = (stack[sp + 1] << 4) | digit_value(glyph);
            }
            else // If this is the first digit, just push its value
            {
                push(digit_value(glyph));
                digit_flag = true;
            }
        }
        else if (!digit_flag) // If the null digit doesn't proceed a digit, set the digit flag anyways
        {
            digit_flag = true;
        }
    }
    else // Glyph isn't a digit, so proceed into the big switch statement
    {
        if (digit_flag) // If it's not a digit and the previous glyph was a digit, clear the flag
        {
            digit_flag = false;
        }

        // Temporary values
        uint32_t a;
        uint32_t b;
        uint32_t c;

        switch (glyph)
        {
        // Arithmetic glyphs
        case '+': // Summation
            push(pull() + pull());
            break;
        case '-': // Difference
            a = pull();
            push(pull() - a);
            break;
        case '*': // Product
            push(pull() * pull());
            break;
        case '/': // Division
            a = pull();
            push(pull() / a);
            break;
        case '%': // Modulo
            a = pull();
            push(pull() % a);
            break;
        // Bitwise logic glyphs
        case '|': // Inclusive or
            push(pull() | pull());
            break;
        case '&': // And
            push(pull() & pull());
            break;
        case '^': // Exclusive or
            push(pull() ^ pull());
            break;
        case '~': // Bitwise inversion
            push(pull() ^ 0xffffffff);
            break;
        case '<': // Bit shift left
            a = pull();
            push(pull() << a);
            break;
        case '>': // Bit shift right
            a = pull();
            push(pull() >> a);
            break;
        // Stack manipulation glyphs
        case 'o': // Over
            // TODO: Make stack a bit easier to work with directly
            a = pull();
            b = pull();
            push(b);
            push(a);
            push(b);
            break;
        case 'u': // Duplicate
            a = pull();
            push(a);
            push(a);
            break;
        case 's': // Swap
            a = pull();
            b = pull();
            push(a);
            push(b);
            break;
        case 'r': // Rot
            a = pull();
            b = pull();
            c = pull();
            push(b);
            push(a);
            push(c);
            break;
        // Register access glyphs
        case '!': // Register store
            a = pull();
            register_write(a, pull());
            break;
        case '@': // Register fetch
            push(register_read(pull()));
            break;
        case 'w': // "was", previous palette index
            push(prev_palette_indices[(pull()&0xff)+((frame_index&1)<<8)]);
            break;
        // Comparison glyphs
        case '=': // Equal
            push(pull() == pull() ? TRUE : FALSE);
            break;
        case 'l': // Less than
            a = pull();
            push(pull() < a ? TRUE : FALSE);
            break;
        case 'g': // Greater than
            a = pull();
            push(pull() > a ? TRUE : FALSE);
            break;
        // Flow control glyphs
        case '(': // Skip start
            if (pull() != TRUE)
            {
                if (!glyph_skip())
                {
                    // Didn't find a closing ")" glyph
                    // Prepare for the next loop and immedaitely return
                    next_loop();
                    return;
                }
            }
            break;
        case '?':   // Unconditional skip start (basically an "else" glyph)
            if(!glyph_skip())
            {
                // Didn't find a closing ')' glyph
                // Prepare for the next loop and immedaitely return
                next_loop();
                return;
            }
            break;
        case '.':   // End loop
            next_loop();
            return;
            break;
        case ';': // Outer loop demarcation
            glyph_frame_setup_demarc();
            break;
        case ':': // Inner loop marker
            glyph_frame_loop_demarc();
            break;
        case '[':   // Bind
            if(!glyph_bind())
            {
                // Didn't find a closing ']' glyph
                next_loop();
                return;
            }
            break;
        case ']':   // Return
            glyph_return();
            break;
        case 0x00: // Null-termination of the expression
            next_loop();
            return;
            break;
        // Palette manipulation glyphs
        case 'p': // Set palette
            build_palette();
            break;
        case 'i': // Push LED index
            push(led_index);
            break;
        default:
            // Might be a bound glyph
            glyph_bound();
            break;
        }
    }

    gp++;
}

// Execute one frame
void PIXEL::execute()
{
    // Make sure there is actually an expression loaded
    if(expression_size == 0)
    {
        return;
    }

    // Complete a frame
    while (!frame_complete)
    {
        step();
    }

    // Clear the flag so that it's ready for the next frame
    frame_complete = false;
}

void PIXEL::load_expression(char *expression_string, unsigned int string_length)
{
    expression = expression_string;
    expression_size = string_length;
}