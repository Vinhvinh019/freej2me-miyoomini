#ifndef DEVICE_CONFIG_H
#define DEVICE_CONFIG_H

#include <SDL2/SDL.h>

// Types of input supported by handheld devices
enum InputType {
    INPUT_TYPE_JOYSTICK_HAT,     // D-pad uses SDL_JOYHATMOTION + Buttons (RG35XXH, RG35XX Plus, TrimUI, RG28XX)
    INPUT_TYPE_JOYSTICK_BUTTONS, // D-pad uses Joystick Buttons (GKD Mini Plus)
    INPUT_TYPE_KEYBOARD          // D-pad & Buttons use SDL_KEYDOWN/UP keyboard keys (Miyoo Mini, Ubuntu/PC)
};

// Physical button IDs on the device controller
struct KeyMap {
    int btn_up;
    int btn_down;
    int btn_left;
    int btn_right;
    int btn_a;
    int btn_b;
    int btn_x;
    int btn_y;
    int btn_start;
    int btn_select;
    int btn_l1;
    int btn_r1;
    int btn_l2;
    int btn_r2;
    int btn_vol_up;
    int btn_vol_down;
    int btn_menu;
    int btn_quit1;
    int btn_quit2;
    int btn_l3;
    int btn_r3;

    // Optional override for Nokia J2ME keypad mappings if custom
    int key_left;  // Default: btn_y
    int key_right; // Default: btn_a
    int key_ok;    // Default: btn_x
    int key_star;  // Default: btn_select
    int key_pound; // Default: btn_start
    int key_1;     // Default: btn_l1
    int key_3;     // Default: btn_r1
    int key_7;     // Default: btn_l2
    int key_9;     // Default: btn_r2
    int key_0;     // Default: btn_b
};

// Hat direction mapping (used to translate D-pad Hat directions for rotated screens like RG28XX)
struct HatMap {
    int hat_up_target;    // Target button ID for Hat UP
    int hat_down_target;  // Target button ID for Hat DOWN
    int hat_left_target;  // Target button ID for Hat LEFT
    int hat_right_target; // Target button ID for Hat RIGHT
};

struct DeviceConfig {
    const char* device_name;
    int screen_width;
    int screen_height;
    int default_rotation; // 0, 1, 2...
    InputType input_type;
    KeyMap key_map;
    HatMap hat_map;
    const char* java_max_heap = "-Xmx512m";
    const char* java_min_heap = "-Xms32m";
};

#endif // DEVICE_CONFIG_H
