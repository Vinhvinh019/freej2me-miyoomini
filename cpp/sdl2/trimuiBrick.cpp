#include "sdl2_core.h"

int main(int argc, char* argv[]) {
    DeviceConfig config;
    config.device_name = "TrimUI Brick";
    config.screen_width = 640;
    config.screen_height = 480;
    config.default_rotation = 0;
    config.input_type = INPUT_TYPE_JOYSTICK_HAT;
    config.key_map = {
        .btn_up = 13, .btn_down = 14, .btn_left = 15, .btn_right = 16,
        .btn_a = 1, .btn_b = 0, .btn_x = 3, .btn_y = 2,
        .btn_start = 7, .btn_select = 6,
        .btn_l1 = 4, .btn_r1 = 5, .btn_l2 = 20, .btn_r2 = 21,
        .btn_vol_up = -1, .btn_vol_down = -1,
        .btn_menu = 8, .btn_quit1 = 9, .btn_quit2 = 10,
        .btn_l3 = -1, .btn_r3 = -1,
        .key_left = 2, .key_right = 1, .key_ok = 3, .key_star = 6, .key_pound = 7,
        .key_1 = 4, .key_3 = 5, .key_7 = 20, .key_9 = 21, .key_0 = 0
    };
    config.hat_map = { 13, 14, 15, 16 };

    return sdl2_core_main(argc, argv, config);
}
