#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <cstring>
#include "font8x8.h"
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
    if (strcmp(label, "Shift") == 0) return 1.5f;
    if (strcmp(label, "OK") == 0)    return 1.6f;
    if (strcmp(label, "<-") == 0)    return 1.5f;
    return 1.0f;
}

inline int vk_draw_string(SDL_Renderer* r, const char* s, int x, int y, int scale, SDL_Color col) {
    draw_string(r, std::string(s), x, y, scale, col);
    return (int)strlen(s) * VK_FONT_W * scale;
}

inline int vk_string_width(const char* s, int scale) {
    return (int)strlen(s) * VK_FONT_W * scale;
}

inline void draw_keyboard(SDL_Renderer* renderer, int vx, int vy, int vw, int vh) {
    int kb_x = vx;
    int kb_y = vy + vh / 2;
    int kb_w = vw;
    int kb_h = vh / 2;

    int header_h = 24;
    int grid_y = kb_y + header_h;
    int grid_h = kb_h - header_h;
    int num_rows = 4;
    int row_h = grid_h / num_rows;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 16, 20, 30, 245);
    SDL_Rect bg = {kb_x, kb_y, kb_w, kb_h};
    SDL_RenderFillRect(renderer, &bg);

    SDL_SetRenderDrawColor(renderer, 26, 32, 48, 250);
    SDL_Rect header_bg = {kb_x, kb_y, kb_w, header_h};
    SDL_RenderFillRect(renderer, &header_bg);

    SDL_SetRenderDrawColor(renderer, 0, 140, 240, 220);
    SDL_RenderDrawLine(renderer, kb_x, kb_y, kb_x + kb_w, kb_y);

    SDL_SetRenderDrawColor(renderer, 50, 60, 85, 200);
    SDL_RenderDrawLine(renderer, kb_x, grid_y - 1, kb_x + kb_w, grid_y - 1);

    SDL_Color white  = {255, 255, 255, 255};
    SDL_Color cyan   = {100, 220, 255, 255};
    SDL_Color gold   = {255, 200, 60, 255};
    SDL_Color dim    = {160, 170, 190, 255};
    SDL_Color green  = {60, 220, 120, 255};

    const char* mode_badge = "[ abc ]";
    SDL_Color badge_col = cyan;
    if (vk_mode == VK_MODE_SYM) {
        mode_badge = "[ #+= ]";
        badge_col = gold;
    } else if (vk_mode == VK_MODE_UPPER) {
        mode_badge = "[ ABC ]";
        badge_col = white;
    }
    vk_draw_string(renderer, mode_badge, kb_x + 10, kb_y + 4, 2, badge_col);

    const char* hints = "(A)Select  (X)Shift  (B)Del  (OK)Done";
    int hints_w = vk_string_width(hints, 1);
    vk_draw_string(renderer, hints, kb_x + kb_w - hints_w - 10, kb_y + 8, 1, dim);

    for (int row = 0; row < num_rows; row++) {
        const char** keys = get_vk_row(row);
        int ncols = count_vk_row(row);
        if (ncols == 0) continue;

        float total_weight = 0.0f;
        for (int col = 0; col < ncols; col++) {
            total_weight += get_key_weight(keys[col]);
        }

        int curr_x = kb_x;
        int y = grid_y + row * row_h;

        for (int col = 0; col < ncols; col++) {
            const char* label = keys[col];
            if (!label) break;

            float w_ratio = get_key_weight(label) / total_weight;
            int kw = (col == ncols - 1) ? (kb_x + kb_w - curr_x) : (int)(kb_w * w_ratio);
            int x = curr_x;
            curr_x += kw;

            bool selected = (row == vk_row && col == vk_col);
            bool isShiftKey = (strcmp(label, "Shift") == 0);
            bool isOkKey    = (strcmp(label, "OK") == 0);
            bool isDelKey   = (strcmp(label, "<-") == 0);
            bool isSpaceKey = (strcmp(label, "Space") == 0);
            bool isSpecial  = isShiftKey || isOkKey || isDelKey || isSpaceKey;

            SDL_Color bg_c, border_c, txt_c;

            if (selected) {
                bg_c     = {0, 130, 240, 255};
                border_c = {180, 230, 255, 255};
                txt_c    = {255, 255, 255, 255};
            } else if (isShiftKey && vk_mode == VK_MODE_UPPER) {
                bg_c     = {80, 70, 200, 240};
                border_c = {140, 130, 255, 255};
                txt_c    = white;
            } else if (isShiftKey && vk_mode == VK_MODE_SYM) {
                bg_c     = {200, 140, 20, 240};
                border_c = {255, 200, 80, 255};
                txt_c    = white;
            } else if (isOkKey) {
                bg_c     = {30, 130, 70, 230};
                border_c = {60, 180, 100, 255};
                txt_c    = green;
            } else if (isSpecial) {
                bg_c     = {45, 52, 72, 230};
                border_c = {75, 85, 115, 200};
                txt_c    = dim;
            } else {
                bg_c     = {32, 38, 54, 220};
                border_c = {58, 68, 92, 190};
                txt_c    = white;
            }

            SDL_Rect keybg = {x + 2, y + 2, kw - 4, row_h - 4};
            SDL_SetRenderDrawColor(renderer, bg_c.r, bg_c.g, bg_c.b, bg_c.a);
            SDL_RenderFillRect(renderer, &keybg);

            SDL_SetRenderDrawColor(renderer, border_c.r, border_c.g, border_c.b, border_c.a);
            SDL_RenderDrawRect(renderer, &keybg);

            if (selected) {
                SDL_Rect keyglow = {x + 3, y + 3, kw - 6, row_h - 6};
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 160);
                SDL_RenderDrawRect(renderer, &keyglow);
            }

            int fscale = 2;
            while (fscale > 1 && (int)strlen(label) * VK_FONT_W * fscale > kw - 6) {
                fscale--;
            }

            int tw = vk_string_width(label, fscale);
            int tx = x + (kw - tw) / 2;
            int ty = y + (row_h - VK_FONT_H * fscale) / 2;

            if (!selected) {
                SDL_Color shadow = {10, 12, 20, 180};
                vk_draw_string(renderer, label, tx + 1, ty + 1, fscale, shadow);
            }
            vk_draw_string(renderer, label, tx, ty, fscale, txt_c);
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
