#include "sdl2_core.h"

int main(int argc, char* argv[]) {
    DeviceConfig config;
    config.device_name = "Anbernic RG35XXH";
    config.screen_width = 640;
    config.screen_height = 480;
    config.default_rotation = 0;
    config.input_type = INPUT_TYPE_JOYSTICK_HAT;
    config.key_map = {
        .btn_up = 0x11, .btn_down = 0x12, .btn_left = 0x13, .btn_right = 0x14,
        .btn_a = 3, .btn_b = 4, .btn_x = 6, .btn_y = 5,
        .btn_start = 10, .btn_select = 9,
        .btn_l1 = 7, .btn_r1 = 8, .btn_l2 = 13, .btn_r2 = 14,
        .btn_vol_up = 2, .btn_vol_down = 1,
        .btn_menu = -1, .btn_quit1 = -1, .btn_quit2 = 0x10,
        .btn_l3 = 12, .btn_r3 = 15,
        .key_left = 5, .key_right = 3, .key_ok = 6, .key_star = 9, .key_pound = 10,
        .key_1 = 7, .key_3 = 8, .key_7 = 13, .key_9 = 14, .key_0 = 4
    };
    config.hat_map = { 0x11, 0x12, 0x13, 0x14 };
    config.java_max_heap = "-Xmx512m"; // RG35XX H has 1GB RAM -> Allocate 512MB Max Heap
    config.java_min_heap = "-Xms128m"; // Avoid frequent young-gen GC resizes during 3D gameplay

    return sdl2_core_main(argc, argv, config);
}
