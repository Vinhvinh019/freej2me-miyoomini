#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "font8x8.h"

// Color Palette Constants - Refined Modern Dark Theme (Graphite Slate + Sky Blue)
namespace UITheme {
    const SDL_Color BG_OVERLAY      = { 6, 9, 14, 180 };
    const SDL_Color CARD_BG         = { 15, 20, 29, 242 };
    const SDL_Color CARD_SURFACE    = { 22, 29, 42, 255 };
    const SDL_Color CARD_BG_ACTIVE  = { 26, 36, 54, 255 };
    const SDL_Color CARD_BORDER     = { 44, 56, 76, 255 };
    const SDL_Color CARD_BORDER_SUB = { 34, 44, 62, 255 };
    const SDL_Color CARD_BORDER_HI  = { 56, 189, 248, 255 };
    const SDL_Color ACCENT_GOLD     = { 248, 250, 252, 255 }; // Crisp Slate-50 white
    const SDL_Color ACCENT_CYAN     = { 56, 189, 248, 255 };  // Sky-400 primary accent
    const SDL_Color ACCENT_PURPLE   = { 129, 140, 248, 255 }; // Indigo-400 secondary
    const SDL_Color ACCENT_GREEN    = { 52, 211, 153, 255 };  // Emerald-400 active/ON
    const SDL_Color ACCENT_RED      = { 248, 113, 113, 255 }; // Red-400 danger/close
    
    const SDL_Color TEXT_PRIMARY    = { 241, 245, 249, 255 };
    const SDL_Color TEXT_SECONDARY  = { 156, 172, 194, 255 };
    const SDL_Color TEXT_MUTED      = { 100, 116, 139, 255 };
    const SDL_Color ROW_HIGHLIGHT_L = { 28, 46, 72, 255 };
    const SDL_Color ROW_HIGHLIGHT_R = { 22, 36, 58, 255 };
}

// Smooth anti-aliased filled rounded rectangle (fast interior rects + SDF AA corners)
inline void ui_draw_rounded_box(SDL_Renderer* renderer, const SDL_Rect& r, int radius, SDL_Color color) {
    if (r.w <= 0 || r.h <= 0 || color.a == 0) return;
    int rad = std::min(radius, std::min(r.w, r.h) / 2);
    if (rad <= 1) {
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderFillRect(renderer, &r);
        return;
    }

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    // 3 non-overlapping interior rects
    SDL_Rect rect_mid   = { r.x + rad, r.y, r.w - rad * 2, r.h };
    SDL_Rect rect_left  = { r.x, r.y + rad, rad, r.h - rad * 2 };
    SDL_Rect rect_right = { r.x + r.w - rad, r.y + rad, rad, r.h - rad * 2 };
    if (rect_mid.w > 0) SDL_RenderFillRect(renderer, &rect_mid);
    if (rect_left.h > 0) {
        SDL_RenderFillRect(renderer, &rect_left);
        SDL_RenderFillRect(renderer, &rect_right);
    }

    // 4 smooth anti-aliased corners via subpixel circle SDF
    float rf = (float)rad - 0.5f;
    for (int dy = 0; dy < rad; ++dy) {
        float cy = (float)(rad - 1 - dy) + 0.5f;
        int solid_start = rad;
        for (int dx = 0; dx < rad; ++dx) {
            float cx = (float)(rad - 1 - dx) + 0.5f;
            float dist = std::sqrt(cx * cx + cy * cy) - rf;
            if (dist <= -0.5f) {
                solid_start = dx;
                break;
            } else if (dist < 0.5f) {
                float cov = 0.5f - dist;
                Uint8 a = (Uint8)(color.a * cov + 0.5f);
                if (a > 0) {
                    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, a);
                    SDL_RenderDrawPoint(renderer, r.x + dx, r.y + dy);
                    SDL_RenderDrawPoint(renderer, r.x + r.w - 1 - dx, r.y + dy);
                    SDL_RenderDrawPoint(renderer, r.x + dx, r.y + r.h - 1 - dy);
                    SDL_RenderDrawPoint(renderer, r.x + r.w - 1 - dx, r.y + r.h - 1 - dy);
                }
            }
        }
        if (solid_start < rad) {
            SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
            int span = rad - solid_start;
            if (span == 1) {
                SDL_RenderDrawPoint(renderer, r.x + solid_start, r.y + dy);
                SDL_RenderDrawPoint(renderer, r.x + r.w - 1 - solid_start, r.y + dy);
                SDL_RenderDrawPoint(renderer, r.x + solid_start, r.y + r.h - 1 - dy);
                SDL_RenderDrawPoint(renderer, r.x + r.w - 1 - solid_start, r.y + r.h - 1 - dy);
            } else {
                SDL_RenderDrawLine(renderer, r.x + solid_start, r.y + dy, r.x + rad - 1, r.y + dy);
                SDL_RenderDrawLine(renderer, r.x + r.w - rad, r.y + dy, r.x + r.w - 1 - solid_start, r.y + dy);
                SDL_RenderDrawLine(renderer, r.x + solid_start, r.y + r.h - 1 - dy, r.x + rad - 1, r.y + r.h - 1 - dy);
                SDL_RenderDrawLine(renderer, r.x + r.w - rad, r.y + r.h - 1 - dy, r.x + r.w - 1 - solid_start, r.y + r.h - 1 - dy);
            }
        }
    }
}

// Smooth anti-aliased 1px rounded border (zero jagged corners, zero corner blobs)
inline void ui_draw_rounded_border(SDL_Renderer* renderer, const SDL_Rect& r, int radius, SDL_Color color) {
    if (r.w <= 0 || r.h <= 0 || color.a == 0) return;
    int rad = std::min(radius, std::min(r.w, r.h) / 2);
    if (rad <= 1) {
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDrawRect(renderer, &r);
        return;
    }

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    // Four crisp straight edges
    if (r.w > rad * 2) {
        SDL_RenderDrawLine(renderer, r.x + rad, r.y, r.x + r.w - rad - 1, r.y);
        SDL_RenderDrawLine(renderer, r.x + rad, r.y + r.h - 1, r.x + r.w - rad - 1, r.y + r.h - 1);
    }
    if (r.h > rad * 2) {
        SDL_RenderDrawLine(renderer, r.x, r.y + rad, r.x, r.y + r.h - rad - 1);
        SDL_RenderDrawLine(renderer, r.x + r.w - 1, r.y + rad, r.x + r.w - 1, r.y + r.h - rad - 1);
    }

    // 4 smooth anti-aliased 1px corner arcs via ring SDF
    float rf = (float)rad - 0.5f;
    for (int dy = 0; dy < rad; ++dy) {
        float cy = (float)(rad - 1 - dy) + 0.5f;
        for (int dx = 0; dx < rad; ++dx) {
            float cx = (float)(rad - 1 - dx) + 0.5f;
            float dist = std::fabs(std::sqrt(cx * cx + cy * cy) - rf);
            if (dist < 1.0f) {
                float cov = 1.0f - dist;
                Uint8 a = (Uint8)(color.a * cov + 0.5f);
                if (a > 0) {
                    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, a);
                    SDL_RenderDrawPoint(renderer, r.x + dx, r.y + dy);
                    SDL_RenderDrawPoint(renderer, r.x + r.w - 1 - dx, r.y + dy);
                    SDL_RenderDrawPoint(renderer, r.x + dx, r.y + r.h - 1 - dy);
                    SDL_RenderDrawPoint(renderer, r.x + r.w - 1 - dx, r.y + r.h - 1 - dy);
                }
            }
        }
    }
}

// Fast flat fill replacement for legacy per-column horizontal gradient (avoids 500+ DrawLine calls/frame)
inline void ui_draw_gradient_h(SDL_Renderer* renderer, const SDL_Rect& r, SDL_Color c1, SDL_Color c2) {
    if (r.w <= 0 || r.h <= 0) return;
    SDL_Color mid = {
        (Uint8)(((int)c1.r + (int)c2.r) / 2),
        (Uint8)(((int)c1.g + (int)c2.g) / 2),
        (Uint8)(((int)c1.b + (int)c2.b) / 2),
        (Uint8)(((int)c1.a + (int)c2.a) / 2)
    };
    SDL_SetRenderDrawColor(renderer, mid.r, mid.g, mid.b, mid.a);
    SDL_RenderFillRect(renderer, &r);
}

// Fast rounded flat fill replacement for legacy per-column rounded gradient
inline void ui_draw_rounded_gradient_h(SDL_Renderer* renderer, const SDL_Rect& r, int radius, SDL_Color c1, SDL_Color /*c2*/) {
    if (r.w <= 0 || r.h <= 0) return;
    ui_draw_rounded_box(renderer, r, radius, c1);
}

// Fast flat vertical fill
inline void ui_draw_gradient_v(SDL_Renderer* renderer, const SDL_Rect& r, SDL_Color c1, SDL_Color c2) {
    ui_draw_gradient_h(renderer, r, c1, c2);
}

// Draw a modern minimal Toggle Switch widget
inline void ui_draw_toggle_switch(SDL_Renderer* renderer, int x, int y, bool is_on) {
    int w = 40;
    int h = 20;
    SDL_Rect track = { x, y, w, h };
    
    if (is_on) {
        ui_draw_rounded_box(renderer, track, 10, SDL_Color{ 16, 185, 129, 255 });
        SDL_Rect thumb = { x + w - 18, y + 2, 16, 16 };
        ui_draw_rounded_box(renderer, thumb, 8, SDL_Color{ 255, 255, 255, 255 });
    } else {
        ui_draw_rounded_box(renderer, track, 10, SDL_Color{ 51, 65, 85, 255 });
        SDL_Rect thumb = { x + 2, y + 2, 16, 16 };
        ui_draw_rounded_box(renderer, thumb, 8, SDL_Color{ 203, 213, 225, 255 });
    }
}

// Draw a badge pill with text
inline void ui_draw_badge(SDL_Renderer* renderer, int x, int y, const std::string& text, SDL_Color bg, SDL_Color fg) {
    int text_w = get_string_width(renderer, text, 1);
    int pad_x = 8;
    int badge_w = text_w + pad_x * 2;
    int badge_h = 20;
    SDL_Rect r = { x, y, badge_w, badge_h };
    ui_draw_rounded_box(renderer, r, 5, bg);
    draw_string_centered(renderer, text, x + badge_w / 2, y + 2, 1, fg);
}

// Draw a modern keycap hint (e.g. [A] Chọn) with cohesive slate pill styling
inline void ui_draw_keycap_hint(SDL_Renderer* renderer, const std::string& key, const std::string& label, int x, int y, SDL_Color key_col = UITheme::ACCENT_CYAN, SDL_Color label_col = UITheme::TEXT_SECONDARY) {
    int key_w = get_string_width(renderer, key, 1) + 12;
    SDL_Rect key_rect = { x, y, key_w, 22 };
    ui_draw_rounded_box(renderer, key_rect, 6, SDL_Color{ 30, 41, 59, 255 });
    
    bool is_red = (key_col.r == UITheme::ACCENT_RED.r && key_col.g == UITheme::ACCENT_RED.g && key_col.b == UITheme::ACCENT_RED.b);
    SDL_Color border_col = is_red ? SDL_Color{ 248, 113, 113, 160 } : SDL_Color{ 62, 78, 104, 255 };
    ui_draw_rounded_border(renderer, key_rect, 6, border_col);
    draw_string_centered(renderer, key, x + key_w / 2, y + 3, 1, key_col);
    
    draw_string(renderer, label, x + key_w + 8, y + 3, 1, label_col);
}

// Draw modern vertical scrollbar track and thumb indicator
inline void ui_draw_scrollbar(SDL_Renderer* renderer, int x, int y, int h, int total_items, int visible_items, float current_scroll) {
    if (total_items <= visible_items || total_items <= 0 || visible_items <= 0) return;

    // Background track
    SDL_Rect track = { x, y, 4, h };
    ui_draw_rounded_box(renderer, track, 2, SDL_Color{ 18, 26, 38, 220 });

    // Thumb calculation
    int thumb_h = std::max(18, (int)((float)visible_items / (float)total_items * (float)h));
    int max_scroll = std::max(1, total_items - visible_items);
    float ratio = std::max(0.0f, std::min(1.0f, current_scroll / (float)max_scroll));
    int thumb_y = y + (int)(ratio * (float)(h - thumb_h) + 0.5f);

    SDL_Rect thumb = { x, thumb_y, 4, thumb_h };
    ui_draw_rounded_box(renderer, thumb, 2, UITheme::ACCENT_CYAN);
}

// Draw a stylish retro Java Coffee Cup placeholder icon for games without custom art
inline void ui_draw_java_placeholder_icon(SDL_Renderer* renderer, const SDL_Rect& r, const std::string& name) {
    // 1. Background card
    ui_draw_rounded_box(renderer, r, 6, SDL_Color{ 24, 32, 48, 255 });
    ui_draw_rounded_border(renderer, r, 6, SDL_Color{ 45, 60, 85, 255 });

    int cx = r.x + r.w / 2;
    int cy = r.y + 24;

    // 2. Coffee steam curves (Gold & Red accents)
    SDL_SetRenderDrawColor(renderer, UITheme::ACCENT_GOLD.r, UITheme::ACCENT_GOLD.g, UITheme::ACCENT_GOLD.b, 230);
    SDL_RenderDrawLine(renderer, cx - 4, cy - 8, cx - 2, cy - 12);
    SDL_RenderDrawLine(renderer, cx - 2, cy - 12, cx - 4, cy - 16);

    SDL_SetRenderDrawColor(renderer, UITheme::ACCENT_RED.r, UITheme::ACCENT_RED.g, UITheme::ACCENT_RED.b, 230);
    SDL_RenderDrawLine(renderer, cx + 2, cy - 8, cx + 4, cy - 12);
    SDL_RenderDrawLine(renderer, cx + 4, cy - 12, cx + 2, cy - 16);

    // 3. Coffee cup body
    SDL_Rect cup_body = { cx - 10, cy - 6, 20, 14 };
    ui_draw_rounded_box(renderer, cup_body, 3, SDL_Color{ 38, 90, 140, 255 });
    ui_draw_rounded_border(renderer, cup_body, 3, UITheme::ACCENT_CYAN);

    // 4. Cup handle on right
    SDL_Rect handle = { cx + 9, cy - 4, 4, 8 };
    ui_draw_rounded_border(renderer, handle, 2, UITheme::ACCENT_CYAN);

    // 5. Cup saucer
    SDL_Rect saucer = { cx - 13, cy + 9, 26, 2 };
    ui_draw_rounded_box(renderer, saucer, 1, UITheme::ACCENT_CYAN);

    // 6. Abbreviated game label text at the bottom
    std::string label = name;
    if (label.length() > 3) label = label.substr(0, 3);
    draw_string_centered(renderer, label, cx, r.y + r.h - 18, 1, UITheme::ACCENT_GOLD);
}

// Session LED status enum for running game cards
enum SessionLedStatus {
    LED_STATUS_ACTIVE     = 0, // Currently active game (Sky Blue)
    LED_STATUS_BACKGROUND = 1, // Running in background (Yellow)
    LED_STATUS_PAUSED     = 2  // Paused game (Smoky Gray)
};

inline SDL_Color ui_get_led_color(SessionLedStatus status) {
    if (status == LED_STATUS_ACTIVE)     return SDL_Color{ 56, 189, 248, 255 };  // Xanh dương (Sky Blue)
    if (status == LED_STATUS_BACKGROUND) return SDL_Color{ 250, 204, 21, 255 };  // Vàng (Yellow)
    return SDL_Color{ 148, 163, 184, 255 };                                      // Xám khói (Smoky Gray)
}

// Draw clean minimal status LED dot in top-right corner of a game card (with dark halo for contrast)
inline void ui_draw_session_status_led(SDL_Renderer* renderer, int card_x, int card_y, int card_w, int /*card_h*/, SessionLedStatus status) {
    SDL_Color led_col = ui_get_led_color(status);
    SDL_Rect halo = { card_x + card_w - 14, card_y + 4, 10, 10 };
    SDL_Rect dot  = { card_x + card_w - 13, card_y + 5, 8, 8 };
    ui_draw_rounded_box(renderer, halo, 5, SDL_Color{ 10, 14, 22, 230 });
    ui_draw_rounded_box(renderer, dot, 4, led_col);
}

// Draw polished geometrically-centered vector "+" tile for adding a new game
inline void ui_draw_add_game_tile(SDL_Renderer* renderer, const SDL_Rect& r, bool is_focused) {
    SDL_Color bg = is_focused ? SDL_Color{ 22, 36, 56, 255 } : SDL_Color{ 18, 25, 38, 255 };
    ui_draw_rounded_box(renderer, r, 6, bg);

    int cx = r.x + r.w / 2;
    int cy = r.y + r.h / 2;

    // Subtle circular badge behind the vector plus
    int circle_d = 30;
    SDL_Rect circle = { cx - circle_d / 2, cy - circle_d / 2, circle_d, circle_d };
    ui_draw_rounded_box(renderer, circle, circle_d / 2, is_focused ? SDL_Color{ 30, 54, 84, 255 } : SDL_Color{ 26, 36, 54, 255 });
    ui_draw_rounded_border(renderer, circle, circle_d / 2, is_focused ? UITheme::ACCENT_CYAN : SDL_Color{ 52, 68, 94, 255 });

    // Crisp 2px-thick geometrically centered vector "+"
    SDL_Color plus_col = is_focused ? UITheme::ACCENT_CYAN : UITheme::TEXT_SECONDARY;
    SDL_Rect h_bar = { cx - 7, cy - 1, 14, 2 };
    SDL_Rect v_bar = { cx - 1, cy - 7, 2, 14 };
    SDL_SetRenderDrawColor(renderer, plus_col.r, plus_col.g, plus_col.b, plus_col.a);
    SDL_RenderFillRect(renderer, &h_bar);
    SDL_RenderFillRect(renderer, &v_bar);
}

// Draw subtle, non-intrusive running status indicator (Mini blue LED dot)
inline void ui_draw_running_badge(SDL_Renderer* renderer, int card_x, int card_y, int card_w, int card_h) {
    ui_draw_session_status_led(renderer, card_x, card_y, card_w, card_h, LED_STATUS_ACTIVE);
}

// Draw prominent, sharp focus selection frame with corner brackets for Java Grid & Horizontal Switcher
inline void ui_draw_grid_selection_frame(SDL_Renderer* renderer, int sel_x, int sel_y, int size) {
    SDL_Rect sel_rect = { sel_x - 3, sel_y - 3, size + 6, size + 6 };

    ui_draw_rounded_border(renderer, sel_rect, 6, UITheme::ACCENT_CYAN);
    SDL_Rect inner_rect = { sel_rect.x + 1, sel_rect.y + 1, sel_rect.w - 2, sel_rect.h - 2 };
    ui_draw_rounded_border(renderer, inner_rect, 5, SDL_Color{ 56, 189, 248, 160 });

    // High-contrast crisp corner brackets
    int clen = 9;
    SDL_SetRenderDrawColor(renderer, 248, 250, 252, 255);

    // Top-Left corner
    SDL_RenderDrawLine(renderer, sel_rect.x - 1, sel_rect.y - 1, sel_rect.x + clen, sel_rect.y - 1);
    SDL_RenderDrawLine(renderer, sel_rect.x - 1, sel_rect.y - 1, sel_rect.x - 1, sel_rect.y + clen);

    // Top-Right corner
    SDL_RenderDrawLine(renderer, sel_rect.x + sel_rect.w - clen, sel_rect.y - 1, sel_rect.x + sel_rect.w, sel_rect.y - 1);
    SDL_RenderDrawLine(renderer, sel_rect.x + sel_rect.w, sel_rect.y - 1, sel_rect.x + sel_rect.w, sel_rect.y + clen);

    // Bottom-Left corner
    SDL_RenderDrawLine(renderer, sel_rect.x - 1, sel_rect.y + sel_rect.h, sel_rect.x + clen, sel_rect.y + sel_rect.h);
    SDL_RenderDrawLine(renderer, sel_rect.x - 1, sel_rect.y + sel_rect.h - clen, sel_rect.x - 1, sel_rect.y + sel_rect.h);

    // Bottom-Right corner
    SDL_RenderDrawLine(renderer, sel_rect.x + sel_rect.w - clen, sel_rect.y + sel_rect.h, sel_rect.x + sel_rect.w, sel_rect.y + sel_rect.h);
    SDL_RenderDrawLine(renderer, sel_rect.x + sel_rect.w, sel_rect.y + sel_rect.h - clen, sel_rect.x + sel_rect.w, sel_rect.y + sel_rect.h);
}

// Draw window overlay container with translucent glass backdrop, single hairline border, and clean header
inline void ui_draw_window_frame(SDL_Renderer* renderer, const SDL_Rect& box, const std::string& title, const std::string& badge_text = "") {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, UITheme::BG_OVERLAY.r, UITheme::BG_OVERLAY.g, UITheme::BG_OVERLAY.b, UITheme::BG_OVERLAY.a);
    SDL_RenderFillRect(renderer, NULL);

    ui_draw_rounded_box(renderer, box, 12, UITheme::CARD_BG);
    ui_draw_rounded_border(renderer, box, 12, UITheme::CARD_BORDER);

    if (!title.empty()) {
        draw_string(renderer, title, box.x + 20, box.y + 13, 1, UITheme::TEXT_PRIMARY);
        if (!badge_text.empty()) {
            int badge_w = get_string_width(renderer, badge_text, 1) + 16;
            ui_draw_badge(renderer, box.x + box.w - badge_w - 18, box.y + 9, badge_text, SDL_Color{ 30, 41, 59, 255 }, UITheme::ACCENT_CYAN);
        }
    }

    // Subtle 1px header divider + subtle footer divider
    SDL_SetRenderDrawColor(renderer, 38, 48, 66, 255);
    SDL_RenderDrawLine(renderer, box.x + 16, box.y + 38, box.x + box.w - 16, box.y + 38);
    SDL_RenderDrawLine(renderer, box.x + 16, box.y + box.h - 44, box.x + box.w - 16, box.y + box.h - 44);
}

// Helper for frame-rate independent smooth animation lerp
inline float ui_lerp(float current, float target, float speed, float dt) {
    if (std::abs(target - current) < 0.001f) return target;
    float factor = 1.0f - std::exp(-speed * dt);
    return current + (target - current) * factor;
}

// Draw animated selection highlight bar (minimal flat pill + left sky-blue accent bar)
inline void ui_draw_selection_bar(SDL_Renderer* renderer, int x, int y, int w, int h) {
    SDL_Rect row_rect = { x, y, w, h };
    ui_draw_rounded_box(renderer, row_rect, 8, UITheme::ROW_HIGHLIGHT_L);
    ui_draw_rounded_border(renderer, row_rect, 8, SDL_Color{ 56, 189, 248, 170 });
    SDL_Rect pill = { row_rect.x + 3, row_rect.y + 6, 3, row_rect.h - 12 };
    ui_draw_rounded_box(renderer, pill, 1, UITheme::ACCENT_CYAN);
}

// Draw a single menu row: left-aligned label, right-aligned value / toggle / chevron (zero overlap)
inline void ui_draw_menu_row(SDL_Renderer* renderer, int x, int y, int w, int h, const std::string& label, const std::string& val_or_desc, int /*opt_x*/, bool is_sel, bool is_toggle = false, bool toggle_state = false, bool is_arrow = false, bool draw_bg = true) {
    SDL_Rect row_rect = { x, y, w, h };

    if (is_sel && draw_bg) {
        ui_draw_selection_bar(renderer, x, y, w, h);
    }

    int text_y = y + (h - 16) / 2;
    SDL_Color label_col = is_sel ? UITheme::TEXT_PRIMARY : UITheme::TEXT_SECONDARY;
    draw_string(renderer, label, x + 18, text_y, 1, label_col);

    int right_edge = x + w - 16;
    if (is_toggle) {
        ui_draw_toggle_switch(renderer, right_edge - 40, y + (h - 20) / 2, toggle_state);
    } else if (is_arrow) {
        draw_string_right(renderer, ">", right_edge, text_y, 1, is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_MUTED);
        if (!val_or_desc.empty()) {
            draw_string_right(renderer, val_or_desc, right_edge - 18, text_y, 1, is_sel ? UITheme::TEXT_SECONDARY : UITheme::TEXT_MUTED);
        }
    } else if (!val_or_desc.empty()) {
        std::string disp = is_sel ? ("< " + val_or_desc + " >") : val_or_desc;
        draw_string_right(renderer, disp, right_edge, text_y, 1, is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_PRIMARY);
    }
}

// Draw keymap tip card
inline void ui_draw_tip_card(SDL_Renderer* renderer, const SDL_Rect& r, const std::string& title, const std::vector<std::string>& lines) {
    ui_draw_rounded_box(renderer, r, 8, SDL_Color{ 16, 22, 34, 255 });
    ui_draw_rounded_border(renderer, r, 8, UITheme::CARD_BORDER);

    int text_y = r.y + 12;
    if (!title.empty()) {
        draw_string(renderer, title, r.x + 16, text_y, 1, UITheme::ACCENT_GOLD);
        text_y += 24;
    }
    for (size_t i = 0; i < lines.size(); i++) {
        SDL_Color c = (i == lines.size() - 1) ? UITheme::TEXT_MUTED : UITheme::TEXT_SECONDARY;
        draw_string(renderer, lines[i], r.x + 16, text_y, 1, c);
        text_y += 22;
    }
}
