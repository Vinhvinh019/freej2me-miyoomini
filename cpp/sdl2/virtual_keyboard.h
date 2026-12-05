#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <cstring>
#include "font8x8.h"
#include "ui_renderer.h"
#include "ipc_protocol.h"

// Virtual Keyboard State
static bool vk_active = false;
static bool vk_is_form_textbox = false;
static int  vk_row    = 0;
static int  vk_col    = 0;

enum VkMode {
    VK_MODE_LOWER = 0,
    VK_MODE_UPPER = 1,
    VK_MODE_SYM   = 2
};
static int vk_mode = VK_MODE_LOWER;
static uint32_t vk_last_poll = 0;

static const char* VK_LOWER[4][13] = {
    {"1","2","3","4","5","6","7","8","9","0","<-",nullptr,nullptr},
    {"q","w","e","r","t","y","u","i","o","p","Shift",nullptr,nullptr},
    {"a","s","d","f","g","h","j","k","l",",",".",nullptr,nullptr},
    {"z","x","c","v","b","n","m","Space","OK",nullptr,nullptr,nullptr}
};
static const char* VK_UPPER[4][13] = {
    {"1","2","3","4","5","6","7","8","9","0","<-",nullptr,nullptr},
    {"Q","W","E","R","T","Y","U","I","O","P","Shift",nullptr,nullptr},
    {"A","S","D","F","G","H","J","K","L",";",":",nullptr,nullptr},
    {"Z","X","C","V","B","N","M","Space","OK",nullptr,nullptr,nullptr}
};
static const char* VK_SYM[4][13] = {
    {"~","`","@","#","$","%","^","&","*","(",")",nullptr,nullptr},
    {"{","}","[","]","<",">","/","\\","|","+","Shift",nullptr,nullptr},
    {"=","\"","'",":",";","?","!","-","_","<-",nullptr,nullptr,nullptr},
    {"@",".",":","/","-","_","#","Space","OK",nullptr,nullptr,nullptr}
};

inline const char** get_vk_row(int row) {
    if (vk_mode == VK_MODE_SYM)   return (const char**)VK_SYM[row];
    if (vk_mode == VK_MODE_UPPER) return (const char**)VK_UPPER[row];
    return (const char**)VK_LOWER[row];
}

inline int count_vk_row(int row) {
    const char** r = get_vk_row(row);
    int n = 0;
    while (n < 12 && r[n] != nullptr) n++;
    return n;
}

static int vk_last_file_val = 0;

inline void vk_poll_state() {
    uint32_t now = SDL_GetTicks();
    if (now - vk_last_poll < 50) return;
    vk_last_poll = now;
    FILE* f = fopen("/tmp/freej2me_kb", "r");
    if (!f) return;
    int val = 0;
    if (fscanf(f, "%d", &val) == 1) {
        if (val != vk_last_file_val) {
            vk_last_file_val = val;
            bool new_active = (val >= 1);
            vk_is_form_textbox = (val == 2);
            if (new_active && !vk_active) {
                vk_row = 0; vk_col = 0; vk_mode = VK_MODE_LOWER;
            }
            vk_active = new_active;
        }
    }
    fclose(f);
}

#define VK_FONT_W 8
#define VK_FONT_H 8
#define VK_FONT_SCALE 2

inline float get_key_weight(const char* label) {
    if (!label) return 1.0f;
    if (strcmp(label, "Space") == 0) return 2.4f;
    if (strcmp(label, "Shift") == 0) return 1.4f;
    if (strcmp(label, "OK") == 0)    return 1.8f;
    if (strcmp(label, "<-") == 0)    return 1.4f;
    return 1.0f;
}

inline void draw_keyboard(SDL_Renderer* renderer, int vx, int vy, int vw, int vh) {
    int kb_x = vx;
    int kb_h = vh / 2;
    int kb_y = vy + vh - kb_h;
    int kb_w = vw;

    int header_h = 34;
    int pad_x = 10;
    int pad_y = 8;
    int gap_x = 5;
    int gap_y = 6;
    int grid_y = kb_y + header_h + pad_y;
    int grid_h = kb_h - header_h - pad_y * 2;
    int num_rows = 4;
    int key_h = (grid_h - gap_y * (num_rows - 1)) / num_rows;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // Matte Graphite Slate backdrop
    SDL_Rect bg = { kb_x, kb_y, kb_w, kb_h };
    SDL_SetRenderDrawColor(renderer, 12, 17, 25, 246);
    SDL_RenderFillRect(renderer, &bg);

    // Subtle header surface
    SDL_Rect header_bg = { kb_x, kb_y, kb_w, header_h };
    SDL_SetRenderDrawColor(renderer, 16, 22, 33, 252);
    SDL_RenderFillRect(renderer, &header_bg);

    // Crisp top accent hairline & header separator
    SDL_SetRenderDrawColor(renderer, UITheme::ACCENT_CYAN.r, UITheme::ACCENT_CYAN.g, UITheme::ACCENT_CYAN.b, 160);
    SDL_RenderDrawLine(renderer, kb_x, kb_y, kb_x + kb_w, kb_y);
    SDL_SetRenderDrawColor(renderer, UITheme::CARD_BORDER_SUB.r, UITheme::CARD_BORDER_SUB.g, UITheme::CARD_BORDER_SUB.b, 255);
    SDL_RenderDrawLine(renderer, kb_x, kb_y + header_h - 1, kb_x + kb_w, kb_y + header_h - 1);

    // Left: Segmented mode switcher pills (abc | ABC | #+=)
    const char* mode_labels[3] = { "abc", "ABC", "#+=" };
    int seg_w = 48;
    int seg_h = 22;
    int seg_y = kb_y + (header_h - seg_h) / 2;
    int seg_x = kb_x + pad_x;
    SDL_Rect track = { seg_x - 2, seg_y - 2, seg_w * 3 + 4, seg_h + 4 };
    ui_draw_rounded_box(renderer, track, 6, SDL_Color{ 10, 14, 22, 255 });
    ui_draw_rounded_border(renderer, track, 6, UITheme::CARD_BORDER_SUB);

    for (int m = 0; m < 3; m++) {
        SDL_Rect pill = { seg_x + m * seg_w, seg_y, seg_w, seg_h };
        bool active = (vk_mode == m);
        if (active) {
            ui_draw_rounded_box(renderer, pill, 5, SDL_Color{ 26, 48, 76, 255 });
            ui_draw_rounded_border(renderer, pill, 5, UITheme::ACCENT_CYAN);
        }
        SDL_Color tc = active ? UITheme::TEXT_PRIMARY : UITheme::TEXT_MUTED;
        draw_string_centered(renderer, mode_labels[m], pill.x + pill.w / 2, pill.y + (pill.h - 8) / 2, 1, tc);
    }

    // Right: Clean keycap hints
    int hint_y = kb_y + (header_h - 18) / 2;
    int right_x = kb_x + kb_w - pad_x;
    ui_draw_keycap_hint(renderer, "B", "Xóa", right_x - 78, hint_y);
    ui_draw_keycap_hint(renderer, "X", "Đổi", right_x - 162, hint_y);
    ui_draw_keycap_hint(renderer, "A", "Nhập", right_x - 252, hint_y, UITheme::ACCENT_CYAN);

    // 4-Row SDF Rounded Keycap Grid
    int usable_w = kb_w - pad_x * 2;
    for (int row = 0; row < num_rows; row++) {
        const char** keys = get_vk_row(row);
        int ncols = count_vk_row(row);
        if (ncols == 0) continue;

        float total_weight = 0.0f;
        for (int col = 0; col < ncols; col++) {
            total_weight += get_key_weight(keys[col]);
        }

        int total_gaps = gap_x * (ncols - 1);
        int avail_w = usable_w - total_gaps;
        int curr_x = kb_x + pad_x;
        int y = grid_y + row * (key_h + gap_y);

        for (int col = 0; col < ncols; col++) {
            const char* label = keys[col];
            if (!label) break;

            float w_ratio = get_key_weight(label) / total_weight;
            int kw = (col == ncols - 1) ? (kb_x + kb_w - pad_x - curr_x) : (int)(avail_w * w_ratio + 0.5f);
            int x = curr_x;
            curr_x += kw + gap_x;

            bool selected   = (row == vk_row && col == vk_col);
            bool isShiftKey = (strcmp(label, "Shift") == 0);
            bool isOkKey    = (strcmp(label, "OK") == 0);
            bool isDelKey   = (strcmp(label, "<-") == 0);
            bool isSpaceKey = (strcmp(label, "Space") == 0);
            bool isSpecial  = isShiftKey || isOkKey || isDelKey || isSpaceKey;

            const char* disp = isDelKey ? "DEL" : label;

            SDL_Color bg_c, border_c, txt_c;
            if (selected && isOkKey) {
                bg_c     = { 24, 148, 104, 255 };
                border_c = { 110, 231, 183, 255 };
                txt_c    = { 255, 255, 255, 255 };
            } else if (selected) {
                bg_c     = { 28, 122, 192, 255 };
                border_c = { 125, 211, 252, 255 };
                txt_c    = { 255, 255, 255, 255 };
            } else if (isOkKey) {
                bg_c     = { 19, 64, 50, 255 };
                border_c = { 46, 168, 124, 200 };
                txt_c    = { 167, 243, 208, 255 };
            } else if (isShiftKey && vk_mode != VK_MODE_LOWER) {
                bg_c     = { 24, 42, 68, 255 };
                border_c = (vk_mode == VK_MODE_SYM) ? UITheme::ACCENT_PURPLE : UITheme::ACCENT_CYAN;
                txt_c    = UITheme::TEXT_PRIMARY;
            } else if (isSpecial) {
                bg_c     = { 18, 25, 38, 255 };
                border_c = { 38, 49, 68, 255 };
                txt_c    = UITheme::TEXT_SECONDARY;
            } else {
                bg_c     = { 25, 33, 48, 255 };
                border_c = { 44, 56, 76, 255 };
                txt_c    = UITheme::TEXT_PRIMARY;
            }

            SDL_Rect keybg = { x, y, kw, key_h };
            // Subtle bottom drop shadow for keycap elevation
            if (!selected) {
                SDL_Rect shadow = { x, y + 2, kw, key_h };
                ui_draw_rounded_box(renderer, shadow, 6, SDL_Color{ 6, 9, 14, 150 });
            }

            ui_draw_rounded_box(renderer, keybg, 6, bg_c);
            ui_draw_rounded_border(renderer, keybg, 6, border_c);

            // Native crisp 16px TTF (scale 1) for all keys — matches menu text sharpness;
            // draw_string centers around expected_h = 8 * scale, so y + (key_h - 8) / 2 is dead-center.
            int fscale = 1;
            int tw = get_string_width(renderer, disp, fscale);
            int tx = x + (kw - tw) / 2;
            int ty = y + (key_h - 8) / 2;

            draw_string(renderer, disp, tx, ty, fscale, txt_c);
        }
    }
}

inline bool vk_handle_key(int sdl_key) {
    if (!vk_active) return false;

    if (sdl_key == SDLK_UP) {
        vk_row = (vk_row - 1 + 4) % 4;
        int mx = count_vk_row(vk_row);
        if (vk_col >= mx) vk_col = mx - 1;
        return true;
    }
    if (sdl_key == SDLK_DOWN) {
        vk_row = (vk_row + 1) % 4;
        int mx = count_vk_row(vk_row);
        if (vk_col >= mx) vk_col = mx - 1;
        return true;
    }
    if (sdl_key == SDLK_LEFT) {
        int mx = count_vk_row(vk_row);
        vk_col = (vk_col - 1 + mx) % mx;
        return true;
    }
    if (sdl_key == SDLK_RIGHT) {
        int mx = count_vk_row(vk_row);
        vk_col = (vk_col + 1) % mx;
        return true;
    }
    if (sdl_key == SDLK_x || sdl_key == SDLK_LSHIFT) {
        vk_mode = (vk_mode + 1) % 3;
        return true;
    }
    if (sdl_key == SDLK_RETURN || sdl_key == SDLK_KP_ENTER) {
        const char* label = get_vk_row(vk_row)[vk_col];
        if (!label) return true;
        if (strcmp(label, "<-") == 0) {
            sendKbAction(0);
        } else if (strcmp(label, "Shift") == 0) {
            vk_mode = (vk_mode + 1) % 3;
        } else if (strcmp(label, "Space") == 0) {
            sendKbChar(' ');
        } else if (strcmp(label, "OK") == 0) {
            sendKbAction(1);
            vk_active = false;
        } else if (strlen(label) == 1) {
            sendKbChar(label[0]);
            if (vk_mode == VK_MODE_UPPER) {
                vk_mode = VK_MODE_LOWER;
            }
        }
        return true;
    }
    return false;
}
