#include "sdl2_core.h"

int main(int argc, char* argv[]) {
    DeviceConfig config;
    config.device_name = "Miyoo Mini";
    config.screen_width = 640;
    config.screen_height = 480;
    config.default_rotation = 0;
    config.input_type = INPUT_TYPE_KEYBOARD;
    config.key_map = {
        .btn_up = SDLK_UP, .btn_down = SDLK_DOWN, .btn_left = SDLK_LEFT, .btn_right = SDLK_RIGHT,
        .btn_a = SDLK_SPACE, .btn_b = SDLK_LCTRL, .btn_x = SDLK_LSHIFT, .btn_y = SDLK_LALT,
        .btn_start = SDLK_RETURN, .btn_select = SDLK_RCTRL,
        .btn_l1 = SDLK_e, .btn_r1 = SDLK_t, .btn_l2 = SDLK_TAB, .btn_r2 = SDLK_BACKSPACE,
        .btn_vol_up = -1, .btn_vol_down = -1,
        .btn_menu = -1, .btn_quit1 = SDLK_ESCAPE, .btn_quit2 = SDLK_HOME,
        .btn_l3 = -1, .btn_r3 = -1,
        .key_left = SDLK_LALT, .key_right = SDLK_SPACE, .key_ok = SDLK_LSHIFT, .key_star = SDLK_RCTRL, .key_pound = SDLK_RETURN,
        .key_1 = SDLK_e, .key_3 = SDLK_t, .key_7 = SDLK_TAB, .key_9 = SDLK_BACKSPACE, .key_0 = SDLK_LCTRL
    };
    config.hat_map = { SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT };

    return sdl2_core_main(argc, argv, config);
}
