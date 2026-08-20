#include "sdl2_core.h"

int main(int argc, char* argv[]) {
    DeviceConfig config;
    config.device_name = "Anbernic RG28XX";
    config.screen_width = 640;
    config.screen_height = 480;
    config.default_rotation = 0;
    config.input_type = INPUT_TYPE_JOYSTICK_HAT;
    config.key_map = {
        .btn_up = 0x11, .btn_down = 0x12, .btn_left = 0x13, .btn_right = 0x14,
        .btn_a = 0, .btn_b = 1, .btn_x = 3, .btn_y = 2,
        .btn_start = 7, .btn_select = 6,
        .btn_l1 = 4, .btn_r1 = 5, .btn_l2 = 9, .btn_r2 = 0xa,
        .btn_vol_up = 0xe, .btn_vol_down = 0xd,
        .btn_menu = -1, .btn_quit1 = -1, .btn_quit2 = 8,
        .btn_l3 = -1, .btn_r3 = -1,
        .key_left = 2, .key_right = 0, .key_ok = 3, .key_star = 6, .key_pound = 7,
        .key_1 = 4, .key_3 = 5, .key_7 = 9, .key_9 = 0xa, .key_0 = 1
    };
    // Rotated Hat mapping for RG28XX
    config.hat_map = { 0x13, 0x14, 0x12, 0x11 };

    return sdl2_core_main(argc, argv, config);
}
