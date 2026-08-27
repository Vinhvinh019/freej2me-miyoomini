#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "font8x8.h"

// Color Palette Constants - Modern Dark Cyber Theme
namespace UITheme {
    const SDL_Color BG_OVERLAY      = { 8, 12, 18, 220 };
    const SDL_Color CARD_BG         = { 22, 28, 40, 255 };
    const SDL_Color CARD_BG_ACTIVE  = { 32, 45, 68, 255 };
    const SDL_Color CARD_BORDER     = { 45, 60, 85, 255 };
    const SDL_Color CARD_BORDER_HI  = { 0, 210, 255, 255 };
    const SDL_Color ACCENT_GOLD     = { 255, 204, 0, 255 };
    const SDL_Color ACCENT_CYAN     = { 0, 225, 255, 255 };
    const SDL_Color ACCENT_PURPLE   = { 170, 90, 255, 255 };
    const SDL_Color ACCENT_GREEN    = { 50, 220, 120, 255 };
    const SDL_Color ACCENT_RED      = { 255, 70, 70, 255 };
    
    const SDL_Color TEXT_PRIMARY    = { 255, 255, 255, 255 };
    const SDL_Color TEXT_SECONDARY  = { 170, 185, 205, 255 };
    const SDL_Color TEXT_MUTED      = { 110, 125, 145, 255 };
    const SDL_Color ROW_HIGHLIGHT_L = { 30, 60, 100, 240 };
    const SDL_Color ROW_HIGHLIGHT_R = { 18, 30, 52, 180 };
}

// Draw a filled rectangle with simple simulated rounded corners
inline void ui_draw_rounded_box(SDL_Renderer* renderer, const SDL_Rect& r, int radius, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    if (radius <= 0 || r.w <= radius * 2 || r.h <= radius * 2) {
        SDL_RenderFillRect(renderer, &r);
        return;
    }

    // Main body vertical and horizontal rectangles
    SDL_Rect rect_mid = { r.x + radius, r.y, r.w - radius * 2, r.h };
    SDL_Rect rect_left = { r.x, r.y + radius, radius, r.h - radius * 2 };
    SDL_Rect rect_right = { r.x + r.w - radius, r.y + radius, radius, r.h - radius * 2 };
    SDL_RenderFillRect(renderer, &rect_mid);
    SDL_RenderFillRect(renderer, &rect_left);
    SDL_RenderFillRect(renderer, &rect_right);

    // Corner pixel approximations for fast smooth appearance
    for (int dy = 0; dy < radius; dy++) {
        int dx = (int)(radius - std::sqrt(radius * radius - (radius - dy) * (radius - dy)) + 0.5f);
        if (dx < 0) dx = 0;
        int line_w = radius - dx;
        if (line_w > 0) {
            // Top-Left
            SDL_RenderDrawLine(renderer, r.x + dx, r.y + dy, r.x + radius - 1, r.y + dy);
            // Top-Right
            SDL_RenderDrawLine(renderer, r.x + r.w - radius, r.y + dy, r.x + r.w - 1 - dx, r.y + dy);
            // Bottom-Left
            SDL_RenderDrawLine(renderer, r.x + dx, r.y + r.h - 1 - dy, r.x + radius - 1, r.y + r.h - 1 - dy);
            // Bottom-Right
            SDL_RenderDrawLine(renderer, r.x + r.w - radius, r.y + r.h - 1 - dy, r.x + r.w - 1 - dx, r.y + r.h - 1 - dy);
        }
    }
}

// Draw a bordered rectangle with simulated rounded corners (continuous edges, no corner gaps)
inline void ui_draw_rounded_border(SDL_Renderer* renderer, const SDL_Rect& r, int radius, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    if (radius <= 0 || r.w <= radius * 2 || r.h <= radius * 2) {
        SDL_RenderDrawRect(renderer, &r);
        return;
    }

    // Four straight outer edges
    SDL_RenderDrawLine(renderer, r.x + radius, r.y, r.x + r.w - radius - 1, r.y);
    SDL_RenderDrawLine(renderer, r.x + radius, r.y + r.h - 1, r.x + r.w - radius - 1, r.y + r.h - 1);
    SDL_RenderDrawLine(renderer, r.x, r.y + radius, r.x, r.y + r.h - radius - 1);
    SDL_RenderDrawLine(renderer, r.x + r.w - 1, r.y + radius, r.x + r.w - 1, r.y + r.h - radius - 1);

    // Corner curves continuous coverage
    int prev_dx = radius;
    for (int dy = 0; dy <= radius; dy++) {
        int dx = (int)(radius - std::sqrt(std::max(0, radius * radius - (radius - dy) * (radius - dy))) + 0.5f);
        
        int x_start = std::min(prev_dx, dx);
        int x_end = std::max(prev_dx, dx);
        
        // Top-Left
        SDL_RenderDrawLine(renderer, r.x + x_start, r.y + dy, r.x + x_end, r.y + dy);
        // Top-Right
        SDL_RenderDrawLine(renderer, r.x + r.w - 1 - x_end, r.y + dy, r.x + r.w - 1 - x_start, r.y + dy);
        // Bottom-Left
        SDL_RenderDrawLine(renderer, r.x + x_start, r.y + r.h - 1 - dy, r.x + x_end, r.y + r.h - 1 - dy);
        // Bottom-Right
        SDL_RenderDrawLine(renderer, r.x + r.w - 1 - x_end, r.y + r.h - 1 - dy, r.x + r.w - 1 - x_start, r.y + r.h - 1 - dy);

        prev_dx = dx;
    }
}

// Draw horizontal gradient rectangle (standard)
inline void ui_draw_gradient_h(SDL_Renderer* renderer, const SDL_Rect& r, SDL_Color c1, SDL_Color c2) {
    if (r.w <= 0 || r.h <= 0) return;
    for (int x = 0; x < r.w; x++) {
        float t = (float)x / (float)std::max(1, r.w - 1);
        Uint8 cr = (Uint8)(c1.r + t * (c2.r - c1.r));
        Uint8 cg = (Uint8)(c1.g + t * (c2.g - c1.g));
        Uint8 cb = (Uint8)(c1.b + t * (c2.b - c1.b));
        Uint8 ca = (Uint8)(c1.a + t * (c2.a - c1.a));
        SDL_SetRenderDrawColor(renderer, cr, cg, cb, ca);
        SDL_RenderDrawLine(renderer, r.x + x, r.y, r.x + x, r.y + r.h - 1);
    }
}

// Draw horizontal gradient rectangle WITH rounded corners (no corner leakage)
inline void ui_draw_rounded_gradient_h(SDL_Renderer* renderer, const SDL_Rect& r, int radius, SDL_Color c1, SDL_Color c2) {
    if (r.w <= 0 || r.h <= 0) return;
    if (radius <= 0) {
        ui_draw_gradient_h(renderer, r, c1, c2);
        return;
    }
    for (int x = 0; x < r.w; x++) {
        float t = (float)x / (float)std::max(1, r.w - 1);
        Uint8 cr = (Uint8)(c1.r + t * (c2.r - c1.r));
        Uint8 cg = (Uint8)(c1.g + t * (c2.g - c1.g));
        Uint8 cb = (Uint8)(c1.b + t * (c2.b - c1.b));
        Uint8 ca = (Uint8)(c1.a + t * (c2.a - c1.a));
        SDL_SetRenderDrawColor(renderer, cr, cg, cb, ca);

        int dy = 0;
        if (x < radius) {
            int dx = radius - 1 - x;
            dy = (int)(radius - std::sqrt(std::max(0, radius * radius - dx * dx)) + 0.5f);
        } else if (x >= r.w - radius) {
            int dx = x - (r.w - radius);
            dy = (int)(radius - std::sqrt(std::max(0, radius * radius - dx * dx)) + 0.5f);
        }

        int y_top = r.y + dy;
        int y_bottom = r.y + r.h - 1 - dy;
        if (y_top <= y_bottom) {
            SDL_RenderDrawLine(renderer, r.x + x, y_top, r.x + x, y_bottom);
        }
    }
}

// Draw vertical gradient rectangle
inline void ui_draw_gradient_v(SDL_Renderer* renderer, const SDL_Rect& r, SDL_Color c1, SDL_Color c2) {
    if (r.w <= 0 || r.h <= 0) return;
    for (int y = 0; y < r.h; y++) {
        float t = (float)y / (float)std::max(1, r.h - 1);
        Uint8 cr = (Uint8)(c1.r + t * (c2.r - c1.r));
        Uint8 cg = (Uint8)(c1.g + t * (c2.g - c1.g));
        Uint8 cb = (Uint8)(c1.b + t * (c2.b - c1.b));
        Uint8 ca = (Uint8)(c1.a + t * (c2.a - c1.a));
        SDL_SetRenderDrawColor(renderer, cr, cg, cb, ca);
        SDL_RenderDrawLine(renderer, r.x, r.y + y, r.x + r.w - 1, r.y + y);
    }
}

// Draw a modern Toggle Switch widget
inline void ui_draw_toggle_switch(SDL_Renderer* renderer, int x, int y, bool is_on) {
    int w = 42;
    int h = 20;
    SDL_Rect track = { x, y, w, h };
    
    if (is_on) {
        // Active Emerald Green Track with border
        ui_draw_rounded_box(renderer, track, 10, SDL_Color{ 14, 165, 95, 255 });
        ui_draw_rounded_border(renderer, track, 10, SDL_Color{ 45, 225, 140, 255 });
        // Glowing white thumb on right
        SDL_Rect thumb = { x + w - 18, y + 2, 16, 16 };
        ui_draw_rounded_box(renderer, thumb, 8, SDL_Color{ 255, 255, 255, 255 });
        // Center accent core
        SDL_Rect dot = { thumb.x + 5, thumb.y + 5, 6, 6 };
        ui_draw_rounded_box(renderer, dot, 3, SDL_Color{ 14, 165, 95, 255 });
    } else {
        // Inactive Slate Track
        ui_draw_rounded_box(renderer, track, 10, SDL_Color{ 28, 34, 48, 255 });
        ui_draw_rounded_border(renderer, track, 10, SDL_Color{ 65, 78, 102, 255 });
        // Slate thumb on left
        SDL_Rect thumb = { x + 2, y + 2, 16, 16 };
        ui_draw_rounded_box(renderer, thumb, 8, SDL_Color{ 140, 155, 178, 255 });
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

// Draw a modern keycap hint (e.g. [A], [Select]) with optional accent color
inline void ui_draw_keycap_hint(SDL_Renderer* renderer, const std::string& key, const std::string& label, int x, int y, SDL_Color key_col = UITheme::ACCENT_CYAN, SDL_Color label_col = UITheme::TEXT_SECONDARY) {
    int key_w = get_string_width(renderer, key, 1) + 10;
    SDL_Rect key_rect = { x, y, key_w, 20 };
    ui_draw_rounded_box(renderer, key_rect, 4, SDL_Color{ 45, 55, 75, 255 });
    
    // If key color is RED, highlight the keycap border with Red
    SDL_Color border_col = (key_col.r == UITheme::ACCENT_RED.r && key_col.g == UITheme::ACCENT_RED.g && key_col.b == UITheme::ACCENT_RED.b) ? UITheme::ACCENT_RED : SDL_Color{ 90, 110, 140, 255 };
    ui_draw_rounded_border(renderer, key_rect, 4, border_col);
    draw_string_centered(renderer, key, x + key_w / 2, y + 2, 1, key_col);
    
    draw_string(renderer, label, x + key_w + 6, y + 2, 1, label_col);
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

// Draw subtle, non-intrusive running status indicator (Mini green LED with soft play dot)
inline void ui_draw_running_badge(SDL_Renderer* renderer, int card_x, int card_y, int card_w, int card_h) {
    // Mini status badge in top-right corner (14x14)
    int tag_w = 14;
    int tag_h = 14;
    SDL_Rect tag = { card_x + card_w - tag_w - 3, card_y + 3, tag_w, tag_h };

    // Dark slate background with soft green border
    ui_draw_rounded_box(renderer, tag, 4, SDL_Color{ 10, 24, 18, 230 });
    ui_draw_rounded_border(renderer, tag, 4, SDL_Color{ 30, 160, 90, 200 });

    // Mini sharp play icon (3px wide) inside badge
    int tx = tag.x + 5;
    int ty = tag.y + 7;
    SDL_SetRenderDrawColor(renderer, 50, 230, 130, 255);
    SDL_RenderDrawLine(renderer, tx, ty - 3, tx, ty + 3);
    SDL_RenderDrawLine(renderer, tx + 1, ty - 2, tx + 1, ty + 2);
    SDL_RenderDrawLine(renderer, tx + 2, ty - 1, tx + 2, ty + 1);
    SDL_RenderDrawPoint(renderer, tx + 3, ty);
}

// Draw prominent, sharp focus selection frame with corner brackets for Java Grid
inline void ui_draw_grid_selection_frame(SDL_Renderer* renderer, int sel_x, int sel_y, int size) {
    SDL_Rect sel_rect = { sel_x - 3, sel_y - 3, size + 6, size + 6 };

    // 1. Dual-line glowing frame
    ui_draw_rounded_border(renderer, sel_rect, 4, UITheme::ACCENT_GOLD);
    SDL_Rect inner_rect = { sel_rect.x + 1, sel_rect.y + 1, sel_rect.w - 2, sel_rect.h - 2 };
    ui_draw_rounded_border(renderer, inner_rect, 3, SDL_Color{ 255, 220, 80, 200 });

    // 2. High-contrast corner brackets (Length 10px, Thickness 2px)
    int clen = 10;
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);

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

// Draw window overlay container with frame, title and accent line
inline void ui_draw_window_frame(SDL_Renderer* renderer, const SDL_Rect& box, const std::string& title, const std::string& badge_text = "") {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 16, 225);
    SDL_RenderFillRect(renderer, NULL);

    ui_draw_rounded_box(renderer, box, 12, UITheme::CARD_BG);
    ui_draw_rounded_border(renderer, box, 12, UITheme::CARD_BORDER);
    SDL_Rect inner_frame = { box.x + 2, box.y + 2, box.w - 4, box.h - 4 };
    ui_draw_rounded_border(renderer, inner_frame, 11, SDL_Color{ 30, 40, 60, 255 });

    if (!title.empty()) {
        if (badge_text.empty()) {
            draw_string_centered(renderer, title, box.x + box.w / 2, box.y + 12, 1, UITheme::ACCENT_GOLD);
        } else {
            draw_string(renderer, title, box.x + 20, box.y + 12, 1, UITheme::ACCENT_GOLD);
            int badge_w = get_string_width(renderer, badge_text, 1) + 16;
            ui_draw_badge(renderer, box.x + box.w - badge_w - 20, box.y + 10, badge_text, SDL_Color{ 30, 45, 70, 255 }, UITheme::ACCENT_CYAN);
        }
    }

    SDL_Rect header_line = { box.x + 14, box.y + 36, box.w - 28, 2 };
    ui_draw_gradient_h(renderer, header_line, UITheme::ACCENT_CYAN, UITheme::ACCENT_PURPLE);
}

// Helper for frame-rate independent smooth animation lerp
inline float ui_lerp(float current, float target, float speed, float dt) {
    if (std::abs(target - current) < 0.001f) return target;
    float factor = 1.0f - std::exp(-speed * dt);
    return current + (target - current) * factor;
}

// Draw animated selection highlight bar
inline void ui_draw_selection_bar(SDL_Renderer* renderer, int x, int y, int w, int h) {
    SDL_Rect row_rect = { x, y, w, h };
    ui_draw_rounded_gradient_h(renderer, row_rect, 8, UITheme::ROW_HIGHLIGHT_L, UITheme::ROW_HIGHLIGHT_R);
    ui_draw_rounded_border(renderer, row_rect, 8, UITheme::ACCENT_CYAN);
    SDL_Rect pill = { row_rect.x + 4, row_rect.y + 4, 4, row_rect.h - 8 };
    ui_draw_rounded_box(renderer, pill, 2, UITheme::ACCENT_GOLD);
}

// Draw a single menu row with left-aligned option value and optional active subtitle
inline void ui_draw_menu_row(SDL_Renderer* renderer, int x, int y, int w, int h, const std::string& label, const std::string& val_or_desc, int opt_x, bool is_sel, bool is_toggle = false, bool toggle_state = false, bool is_arrow = false, bool draw_bg = true) {
    SDL_Rect row_rect = { x, y, w, h };

    if (is_sel) {
        if (draw_bg) {
            ui_draw_rounded_gradient_h(renderer, row_rect, 8, UITheme::ROW_HIGHLIGHT_L, UITheme::ROW_HIGHLIGHT_R);
            ui_draw_rounded_border(renderer, row_rect, 8, UITheme::ACCENT_CYAN);
            SDL_Rect pill = { row_rect.x + 4, row_rect.y + 4, 4, row_rect.h - 8 };
            ui_draw_rounded_box(renderer, pill, 2, UITheme::ACCENT_GOLD);
        }

        draw_string(renderer, label, x + 20, y + (h - 16) / 2, 1, UITheme::ACCENT_GOLD);

        if (is_toggle) {
            ui_draw_toggle_switch(renderer, opt_x, y + (h - 20) / 2, toggle_state);
        } else if (is_arrow) {
            draw_string(renderer, "❯", opt_x, y + (h - 16) / 2, 1, UITheme::ACCENT_CYAN);
            if (!val_or_desc.empty()) {
                draw_string(renderer, val_or_desc, opt_x , y + (h - 16) / 2, 1, UITheme::ACCENT_CYAN);
            }
        } else {
            draw_string(renderer, "< " + val_or_desc + " >", opt_x, y + (h - 16) / 2, 1, UITheme::ACCENT_CYAN);
        }
    } else {
        draw_string(renderer, label, x + 20, y + (h - 16) / 2, 1, UITheme::TEXT_PRIMARY);

        if (is_toggle) {
            ui_draw_toggle_switch(renderer, opt_x, y + (h - 20) / 2, toggle_state);
        } else if (is_arrow) {
            draw_string(renderer, "❯", opt_x, y + (h - 16) / 2, 1, UITheme::TEXT_MUTED);
        } else {
            draw_string(renderer, val_or_desc, opt_x, y + (h - 16) / 2, 1, UITheme::TEXT_SECONDARY);
        }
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
