#pragma once

#include "led_handler.h"
#include <cstdint>

#define EXPRESSION_SIZE 1024
#define PALETTEDEF_SIZE 32
#define STACK_SIZE 32
#define BINDING_DICTIONARY_SIZE 16
#define TRUE 0xffffffff
#define FALSE 0x00000000

const uint8_t sine_table[256] = {
    128, 131, 134, 137, 140, 143, 146, 149, 152, 155, 158, 161, 164, 167, 170, 173,
    176, 179, 182, 185, 187, 190, 193, 195, 198, 201, 203, 206, 208, 210, 213, 215,
    217, 219, 222, 224, 226, 228, 230, 231, 233, 235, 236, 238, 240, 241, 242, 244,
    245, 246, 247, 248, 249, 250, 251, 251, 252, 253, 253, 254, 254, 254, 254, 254,
    255, 254, 254, 254, 254, 254, 253, 253, 252, 251, 251, 250, 249, 248, 247, 246,
    245, 244, 242, 241, 240, 238, 236, 235, 233, 231, 230, 228, 226, 224, 222, 219,
    217, 215, 213, 210, 208, 206, 203, 201, 198, 195, 193, 190, 187, 185, 182, 179,
    176, 173, 170, 167, 164, 161, 158, 155, 152, 149, 146, 143, 140, 137, 134, 131,
    128, 124, 121, 118, 115, 112, 109, 106, 103, 100, 97, 94, 91, 88, 85, 82,
    79, 76, 73, 70, 68, 65, 62, 60, 57, 54, 52, 49, 47, 45, 42, 40,
    38, 36, 33, 31, 29, 27, 25, 24, 22, 20, 19, 17, 15, 14, 13, 11,
    10, 9, 8, 7, 6, 5, 4, 4, 3, 2, 2, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 2, 2, 3, 4, 4, 5, 6, 7, 8, 9,
    10, 11, 13, 14, 15, 17, 19, 20, 22, 24, 25, 27, 29, 31, 33, 36,
    38, 40, 42, 45, 47, 49, 52, 54, 57, 60, 62, 65, 68, 70, 73, 76,
    79, 82, 85, 88, 91, 94, 97, 100, 103, 106, 109, 112, 115, 118, 121, 124
};

struct GlyphBinding
{
    char glyph; // The ASCII symbol for this binding
    uint32_t offset;    // The offset in the expression where execution flow is transfered to
};


class PIXEL
{
public:
    explicit PIXEL(LEDHandler& led_handler);    // Constructor

    void reset();   // Reset the engine
    void step();    // Step through a single glyph execution
    void execute(); // Execute a single frame, running the inner loop for every LED
    void load_expression(char *expression_string, unsigned int string_length);

private:
    // Constants
    const int stack_size = STACK_SIZE;
    const int register_size = 16;
    uint32_t expression_size = 0;

    // Engine register variables
    uint32_t gp;    // Glyph pointer
    uint32_t rp;    // Return pointer
    uint32_t sp;    // Stack pointer
    uint32_t led_count; // The number of LEDs that the engine will loop through
    uint32_t led_index;    // Inner loop index
    uint32_t frame_index;   // Outer loop index
    uint32_t frame_setup_offset; // FSO. Where the outer loop starts in the expression
    uint32_t frame_loop_offset; // FLO. Where the inner loop starts in the expression

    // Glyph execution variables
    bool digit_flag;    // Indicates if the previous glyph was a digit
    uint32_t skip_counter;  // How many "(" glyphs have been encountered
    bool fso_set;    // Indicates that a demarcation glyph was encountered
    bool frame_complete;
    bool nested;    // Indicates if execution is happening inside of a subroutine

    // Engine memory
    uint32_t palette[256];  // Active color palette 
    uint32_t stack[STACK_SIZE];
    uint32_t registers[16];
    uint8_t prev_palette_indices[512];  //Previous palette indices
    GlyphBinding binding_dictionary[BINDING_DICTIONARY_SIZE];
    char *expression;

    // Engine helper registers
    uint8_t sine_result;

    // Other
    LEDHandler& my_led_handler;

    // General engine methods that don't need to be public
    void halt();
    void next_loop();   // Start the next loop cycle

    // Palette methods
    void build_palette();   // Construct a palette from the contents of the stack

    // General engine memory access methods
    void push(uint32_t n);    // Push a number to the stack
    uint32_t pull();    // Pull a number from the stack
    void register_write(uint32_t addr, uint32_t n); // Write a value to the register file
    uint32_t register_read(uint32_t addr);  // Read a value from the register file

    // Glyph methods
    bool glyph_skip();
    void glyph_frame_setup_demarc();
    void glyph_frame_loop_demarc();
    bool glyph_bind();
    void glyph_return();
    void glyph_bound();

};