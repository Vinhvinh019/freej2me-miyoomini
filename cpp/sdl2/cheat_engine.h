#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "ui_renderer.h"
#include "ipc_protocol.h"

struct CheatField {
    std::string full_id;    // "className#fieldName" or "Screen#fieldName"
    std::string class_name; // "className" or "Screen"
    std::string name;       // "fieldName"
    std::string type_tag;   // "i", "s" or "b"
    int value;
    int orig_value;
};

static std::vector<CheatField> c_allCheatFields;    // Fresh snapshot from Java
static std::vector<CheatField> c_cheatCandidates;   // Narrowed down search results
static int c_cheatTotalMemoryFields = 0;
static int c_cheatScanCount = 0;                   // 0: Chưa quét (xem bộ nhớ), 1: First Scan, 2+: Next Scan
static bool c_cheatFilterEditing = false;
static int c_cheatTargetValue = 0;
static int c_cheatSelectedIndex = 0;
static float anim_cheat_scroll = 0.0f;
static Uint32 c_cheatToastTime = 0;
static std::string c_cheatToastMsg = "";

#ifndef MENU_ACTION_DEFINED
#define MENU_ACTION_DEFINED
enum MenuAction {
    ACT_NONE = 0,
    ACT_UP,
    ACT_DOWN,
    ACT_LEFT,
    ACT_RIGHT,
    ACT_SELECT,       // A / Start / Enter
    ACT_BACK,         // B / Select / Escape
    ACT_APPLY,        // Start
    ACT_ACTION_X,     // X (Delete / Close)
    ACT_ACTION_Y,     // Y (Move / Rename)
    ACT_PAGE_UP,      // L1 / L2
    ACT_PAGE_DOWN     // R1 / R2
};
#endif

enum CheatCalcContext {
    CALC_CTX_EDIT_FIELD = 0,
    CALC_CTX_FIRST_SCAN = 1,
    CALC_CTX_NEXT_SCAN = 2
};
static CheatCalcContext c_cheatCalcContext = CALC_CTX_EDIT_FIELD;

// Calculator Modal State
static bool c_cheatCalcActive = false;
static int c_cheatCalcEditingIndex = -1;
static std::string c_cheatCalcStr = "0";
static int c_cheatCalcRow = 0;
static int c_cheatCalcCol = 1; // Bắt đầu ở phím '0' trên hàng 0

enum CheatScanMode {
    CHEAT_SCAN_EXACT = 0,     // = Giá trị cụ thể
    CHEAT_SCAN_INCREASED = 1, // ▲ Đã tăng (+)
    CHEAT_SCAN_DECREASED = 2, // ▼ Đã giảm (-)
    CHEAT_SCAN_CHANGED = 3,   // ✦ Đã thay đổi (≠)
    CHEAT_SCAN_UNCHANGED = 4, // 〓 Không đổi (=)
    CHEAT_SCAN_FUZZY_INIT = 5 // Quét mờ toàn bộ RAM
};
static int c_cheatScanMode = CHEAT_SCAN_EXACT;

inline bool fetch_memory_from_java() {
    c_allCheatFields.clear();
    remove("/tmp/freej2me_cheat_fields");
    remove("/tmp/freej2me_cheat_fields.tmp");
    sendCommandToJava(0x16, 0); // CMD_CHEAT_GET_FIELDS

    int waited = 0;
    while (access("/tmp/freej2me_cheat_fields", F_OK) != 0 && waited < 3000) {
        SDL_Delay(25);
        waited += 25;
    }
    SDL_Delay(15);

    FILE* f = fopen("/tmp/freej2me_cheat_fields", "r");
    if (!f) return false;

    char line[1024];
    if (fgets(line, sizeof(line), f)) {
        c_cheatTotalMemoryFields = atoi(line);
    }
    while (fgets(line, sizeof(line), f)) {
        char* nl = strchr(line, '\n'); if (nl) *nl = 0;
        char* cr = strchr(line, '\r'); if (cr) *cr = 0;
        if (strlen(line) == 0) continue;
        char* p_pipe = strchr(line, '|');
        if (p_pipe) {
            *p_pipe = 0;
            std::string full_id = line;
            char* p_pipe2 = strchr(p_pipe + 1, '|');
            std::string type_tag = "i";
            int val = 0;
            if (p_pipe2) {
                *p_pipe2 = 0;
                val = atoi(p_pipe + 1);
                type_tag = p_pipe2 + 1;
            } else {
                val = atoi(p_pipe + 1);
            }
            std::string cls_name = "";
            std::string f_name = full_id;
            char* p_hash = strchr(line, '#');
            if (p_hash) {
                *p_hash = 0;
                cls_name = line;
                if (cls_name.find("Screen") != 0 && cls_name.find("App") != 0) {
                    size_t last_dot = cls_name.find_last_of('.');
                    if (last_dot != std::string::npos) {
                        cls_name = cls_name.substr(last_dot + 1);
                    }
                }
                f_name = p_hash + 1;
            }
            CheatField cf;
            cf.full_id = full_id;
            cf.class_name = cls_name;
            cf.name = f_name;
            cf.type_tag = type_tag;
            cf.value = val;
            cf.orig_value = val;
            c_allCheatFields.push_back(cf);
        }
    }
    fclose(f);
    if (c_cheatTotalMemoryFields == 0) {
        c_cheatTotalMemoryFields = (int)c_allCheatFields.size();
    }
    return true;
}

inline void on_open_cheat_menu() {
    c_cheatToastTime = 0;
    c_cheatCalcActive = false;
    fetch_memory_from_java();

    if (c_cheatScanCount == 0) {
        c_cheatCandidates.clear();
        c_cheatFilterEditing = false;
        c_cheatSelectedIndex = 0;
        c_cheatScanMode = CHEAT_SCAN_EXACT;
    } else {
        // Refresh values of existing candidates using the newly loaded memory snapshot
        std::map<std::string, int> mem_map;
        for (const auto& item : c_allCheatFields) {
            mem_map[item.full_id] = item.value;
        }
        for (auto& cand : c_cheatCandidates) {
            auto it = mem_map.find(cand.full_id);
            if (it != mem_map.end()) {
                cand.value = it->second;
            }
        }
        c_cheatFilterEditing = false;
        if (c_cheatSelectedIndex >= (int)c_cheatCandidates.size()) {
            c_cheatSelectedIndex = c_cheatCandidates.empty() ? -1 : ((int)c_cheatCandidates.size() - 1);
        }
    }
    anim_cheat_scroll = (float)std::max(0, c_cheatSelectedIndex);
}

inline void load_cheat_fields() {
    on_open_cheat_menu();
}

inline void execute_first_scan(int mode, int target_val) {
    c_cheatCandidates.clear();
    if (mode == CHEAT_SCAN_FUZZY_INIT) {
        c_cheatCandidates = c_allCheatFields;
        c_cheatScanCount = 1;
        c_cheatFilterEditing = false;
        c_cheatSelectedIndex = c_cheatCandidates.empty() ? -1 : 0;
        anim_cheat_scroll = 0.0f;
        c_cheatToastMsg = "Quét mờ: Đã lưu mốc " + std::to_string(c_cheatCandidates.size()) + " biến";
        c_cheatToastTime = SDL_GetTicks() + 2500;
        return;
    }
    for (const auto& item : c_allCheatFields) {
        if (item.value == target_val) {
            c_cheatCandidates.push_back(item);
        }
    }
    c_cheatScanCount = 1;
    c_cheatFilterEditing = false;
    c_cheatSelectedIndex = c_cheatCandidates.empty() ? -1 : 0;
    anim_cheat_scroll = 0.0f;
    c_cheatToastMsg = "Tìm mới: " + std::to_string(c_cheatCandidates.size()) + " ứng viên (= " + std::to_string(target_val) + ")";
    c_cheatToastTime = SDL_GetTicks() + 2500;
}

inline void execute_first_scan(int target_val) {
    execute_first_scan(CHEAT_SCAN_EXACT, target_val);
}

inline void execute_next_scan(int mode, int target_val) {
    fetch_memory_from_java();
    std::map<std::string, int> mem_map;
    for (const auto& item : c_allCheatFields) {
        mem_map[item.full_id] = item.value;
    }

    std::vector<CheatField> narrowed;
    for (auto& cand : c_cheatCandidates) {
        auto it = mem_map.find(cand.full_id);
        int current_val = (it != mem_map.end()) ? it->second : cand.value;
        int prev_val = cand.orig_value;

        bool match = false;
        if (mode == CHEAT_SCAN_EXACT) {
            match = (current_val == target_val);
        } else if (mode == CHEAT_SCAN_INCREASED) {
            match = (current_val > prev_val);
        } else if (mode == CHEAT_SCAN_DECREASED) {
            match = (current_val < prev_val);
        } else if (mode == CHEAT_SCAN_CHANGED) {
            match = (current_val != prev_val);
        } else if (mode == CHEAT_SCAN_UNCHANGED) {
            match = (current_val == prev_val);
        }

        if (match) {
            cand.value = current_val;
            cand.orig_value = current_val;
            narrowed.push_back(cand);
        }
    }
    c_cheatCandidates = narrowed;
    c_cheatScanCount++;
    c_cheatFilterEditing = false;
    c_cheatSelectedIndex = c_cheatCandidates.empty() ? -1 : 0;
    anim_cheat_scroll = 0.0f;

    std::string mode_str = "";
    if (mode == CHEAT_SCAN_EXACT) mode_str = "= " + std::to_string(target_val);
    else if (mode == CHEAT_SCAN_INCREASED) mode_str = "Đã tăng (+)";
    else if (mode == CHEAT_SCAN_DECREASED) mode_str = "Đã giảm (-)";
    else if (mode == CHEAT_SCAN_CHANGED) mode_str = "Đã đổi (≠)";
    else if (mode == CHEAT_SCAN_UNCHANGED) mode_str = "Không đổi (=)";

    c_cheatToastMsg = "Lọc (" + mode_str + "): Còn " + std::to_string(c_cheatCandidates.size()) + " ứng viên";
    c_cheatToastTime = SDL_GetTicks() + 2500;
}

inline void execute_next_scan(int target_val) {
    execute_next_scan(CHEAT_SCAN_EXACT, target_val);
}

inline void reset_cheat_search() {
    c_cheatCalcActive = false;
    c_cheatScanCount = 0;
    c_cheatFilterEditing = false;
    c_cheatCandidates.clear();
    c_cheatSelectedIndex = 0;
    c_cheatScanMode = CHEAT_SCAN_EXACT;
    anim_cheat_scroll = 0.0f;
    c_cheatToastMsg = "Đã đặt lại tìm kiếm (New Scan)";
    c_cheatToastTime = SDL_GetTicks() + 2000;
}

inline void apply_cheat_field(int index) {
    if (index >= 0 && index < (int)c_cheatCandidates.size()) {
        FILE* f = fopen("/tmp/freej2me_cheat_set", "w");
        if (f) {
            fprintf(f, "%s|%d\n", c_cheatCandidates[index].full_id.c_str(), c_cheatCandidates[index].value);
            fclose(f);
            sendCommandToJava(0x17, 0); // CMD_CHEAT_SET_FIELD
            c_cheatCandidates[index].orig_value = c_cheatCandidates[index].value;
            for (auto& item : c_allCheatFields) {
                if (item.full_id == c_cheatCandidates[index].full_id) {
                    item.value = c_cheatCandidates[index].value;
                    item.orig_value = c_cheatCandidates[index].value;
                    break;
                }
            }
            std::string tag = c_cheatCandidates[index].type_tag.empty() ? "i" : c_cheatCandidates[index].type_tag;
            std::string disp_name = "[" + tag + "] " + (c_cheatCandidates[index].class_name.empty()
                ? c_cheatCandidates[index].name
                : (c_cheatCandidates[index].class_name + "." + c_cheatCandidates[index].name));
            c_cheatToastMsg = "Đã áp dụng: " + disp_name + " = " + std::to_string(c_cheatCandidates[index].value);
            c_cheatToastTime = SDL_GetTicks() + 2500;
        }
    }
}

inline void draw_cheat_calculator_modal(SDL_Renderer* renderer);

inline void draw_cheat_menu_ui(SDL_Renderer* renderer, SDL_Rect menu_box, float anim_window_offset_y) {
    std::string win_title = (c_cheatScanCount == 0)
        ? "CÔNG CỤ CHEAT (TÌM KIẾM MỚI)"
        : ("CÔNG CỤ CHEAT (LẦN QUÉT: " + std::to_string(c_cheatScanCount) + ")");

    std::string badge;
    if (c_cheatScanCount == 0) {
        badge = "Bộ nhớ: " + std::to_string(c_cheatTotalMemoryFields) + " Biến";
    } else {
        badge = "Ứng viên: " + std::to_string(c_cheatCandidates.size()) + " Biến";
        if (c_cheatCandidates.size() > 100) badge += " (Hiện 100)";
    }
    ui_draw_window_frame(renderer, menu_box, win_title, badge);

    if (c_cheatScanCount == 0) {
        // First Scan Card (No candidate list shown before first search)
        SDL_Rect first_box = { 44, (int)(48 + anim_window_offset_y + 0.5f), 552, 360 };
        ui_draw_rounded_box(renderer, first_box, 10, SDL_Color{ 14, 20, 32, 255 });
        ui_draw_rounded_border(renderer, first_box, 10, UITheme::CARD_BORDER);

        draw_string_centered(renderer, "NHẬP GIÁ TRỊ CẦN TÌM HOẶC QUÉT MỜ", 320, first_box.y + 35, 1, UITheme::ACCENT_GOLD);

        SDL_Rect val_card = { 130, first_box.y + 80, 380, 68 };
        ui_draw_rounded_box(renderer, val_card, 8, SDL_Color{ 24, 38, 56, 255 });
        ui_draw_rounded_border(renderer, val_card, 8, UITheme::ACCENT_CYAN);
        
        std::string val_str = "";
        std::string mode_desc = "";
        if (c_cheatScanMode == CHEAT_SCAN_EXACT) {
            val_str = "Nhập giá trị";
            mode_desc = "Chế độ: Tìm giá trị số cụ thể (Nhấn [A] để mở máy tính gõ số)";
        } else {
            val_str = "✦ Quét mờ toàn bộ RAM";
            mode_desc = "Chế độ: Lưu snapshot ban đầu để lọc Tăng/Giảm sau này";
        }
        draw_string_centered(renderer, val_str, 320, val_card.y + 24, 1, UITheme::ACCENT_CYAN);

        std::string info_str = "Tổng số biến hoạt động (RAM + JAR): " + std::to_string(c_cheatTotalMemoryFields);
        draw_string_centered(renderer, info_str, 320, first_box.y + 175, 1, UITheme::TEXT_PRIMARY);

        draw_string_centered(renderer, mode_desc, 320, first_box.y + 210, 1, UITheme::ACCENT_GOLD);

        std::string guide_str = (c_cheatScanMode == CHEAT_SCAN_EXACT)
            ? "Nhấn [A] để nhập số và quét. [Lên/Xuống] để đổi chế độ."
            : "Nhấn [A] để lưu snapshot RAM. [Lên/Xuống] để đổi chế độ.";
        draw_string_centered(renderer, guide_str, 320, first_box.y + 245, 1, UITheme::TEXT_SECONDARY);

        std::string sub_hint = "Hỗ trợ: Biến màn hình, đối tượng đang chạy, mảng stats, biến tĩnh, long";
        draw_string_centered(renderer, sub_hint, 320, first_box.y + 278, 1, UITheme::TEXT_MUTED);

        // In-menu toast notification
        if (SDL_GetTicks() < c_cheatToastTime && !c_cheatToastMsg.empty()) {
            SDL_Rect toast_rect = { 140, (int)(368 + anim_window_offset_y + 0.5f), 360, 32 };
            ui_draw_rounded_box(renderer, toast_rect, 6, SDL_Color{ 10, 40, 30, 240 });
            ui_draw_rounded_border(renderer, toast_rect, 6, UITheme::ACCENT_GREEN);
            draw_string_centered(renderer, c_cheatToastMsg, 320, (int)(376 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_GREEN);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        if (c_cheatScanMode == CHEAT_SCAN_EXACT) {
            ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu", 40, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Gõ số & Quét", 210, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
        } else {
            ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu quét", 40, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Lưu snapshot RAM", 210, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
        }
    } else {
        // Filter / Action status banner
        SDL_Rect filter_bar = { 44, (int)(46 + anim_window_offset_y + 0.5f), 552, 34 };
        if (c_cheatFilterEditing) {
            ui_draw_rounded_box(renderer, filter_bar, 6, SDL_Color{ 38, 34, 16, 255 });
            ui_draw_rounded_border(renderer, filter_bar, 6, UITheme::ACCENT_GOLD);
            std::string flabel = "LỌC TIẾP (LẦN " + std::to_string(c_cheatScanCount + 1) + "):";
            draw_string(renderer, flabel, filter_bar.x + 14, filter_bar.y + 9, 1, UITheme::ACCENT_GOLD);
            int flabel_w = get_string_width(renderer, flabel, 1);
            
            std::string fval_str = "";
            if (c_cheatScanMode == CHEAT_SCAN_EXACT) {
                fval_str = "Nhập giá trị";
            } else if (c_cheatScanMode == CHEAT_SCAN_INCREASED) {
                fval_str = "▲ Đã tăng (+)";
            } else if (c_cheatScanMode == CHEAT_SCAN_DECREASED) {
                fval_str = "▼ Đã giảm (-)";
            } else if (c_cheatScanMode == CHEAT_SCAN_CHANGED) {
                fval_str = "✦ Đã thay đổi (≠)";
            } else if (c_cheatScanMode == CHEAT_SCAN_UNCHANGED) {
                fval_str = "〓 Không đổi (=)";
            }
            draw_string(renderer, fval_str, filter_bar.x + 14 + flabel_w + 12, filter_bar.y + 9, 1, UITheme::ACCENT_CYAN);
            draw_string_right(renderer, "A: Quét   B: Hủy", filter_bar.x + filter_bar.w - 14, filter_bar.y + 9, 1, UITheme::TEXT_MUTED);
        } else {
            ui_draw_rounded_box(renderer, filter_bar, 6, SDL_Color{ 16, 22, 34, 255 });
            ui_draw_rounded_border(renderer, filter_bar, 6, UITheme::CARD_BORDER);
            std::string status_lbl = "Lần " + std::to_string(c_cheatScanCount) + ": " + std::to_string(c_cheatCandidates.size()) + " biến";
            draw_string(renderer, status_lbl, filter_bar.x + 14, filter_bar.y + 9, 1, UITheme::ACCENT_CYAN);

            // Button 1: [ 🔍 Lọc tiếp ] (-2)
            SDL_Rect btn_next = { filter_bar.x + filter_bar.w - 248, filter_bar.y + 4, 118, 26 };
            bool sel_next = (c_cheatSelectedIndex == -2);
            if (sel_next) {
                ui_draw_rounded_box(renderer, btn_next, 5, SDL_Color{ 20, 52, 90, 255 });
                ui_draw_rounded_border(renderer, btn_next, 5, UITheme::ACCENT_CYAN);
                draw_string_centered(renderer, "🔍 Lọc tiếp", btn_next.x + btn_next.w / 2, btn_next.y + 6, 1, UITheme::ACCENT_CYAN);
            } else {
                ui_draw_rounded_box(renderer, btn_next, 5, SDL_Color{ 22, 30, 46, 255 });
                ui_draw_rounded_border(renderer, btn_next, 5, UITheme::CARD_BORDER);
                draw_string_centered(renderer, "🔍 Lọc tiếp", btn_next.x + btn_next.w / 2, btn_next.y + 6, 1, UITheme::TEXT_SECONDARY);
            }

            // Button 2: [ 🔄 Quét mới ] (-1)
            SDL_Rect btn_new = { filter_bar.x + filter_bar.w - 124, filter_bar.y + 4, 118, 26 };
            bool sel_new = (c_cheatSelectedIndex == -1);
            if (sel_new) {
                ui_draw_rounded_box(renderer, btn_new, 5, SDL_Color{ 64, 20, 20, 255 });
                ui_draw_rounded_border(renderer, btn_new, 5, UITheme::ACCENT_RED);
                draw_string_centered(renderer, "🔄 Quét mới", btn_new.x + btn_new.w / 2, btn_new.y + 6, 1, UITheme::ACCENT_RED);
            } else {
                ui_draw_rounded_box(renderer, btn_new, 5, SDL_Color{ 22, 30, 46, 255 });
                ui_draw_rounded_border(renderer, btn_new, 5, UITheme::CARD_BORDER);
                draw_string_centered(renderer, "🔄 Quét mới", btn_new.x + btn_new.w / 2, btn_new.y + 6, 1, UITheme::TEXT_MUTED);
            }
        }

        // List area
        SDL_Rect list_area = { 44, (int)(84 + anim_window_offset_y + 0.5f), 552, 324 };
        ui_draw_rounded_box(renderer, list_area, 6, SDL_Color{ 14, 18, 28, 255 });
        ui_draw_rounded_border(renderer, list_area, 6, UITheme::CARD_BORDER);

        if (c_cheatCandidates.empty()) {
            std::string empty_msg = "Không còn biến nào khớp giá trị lọc! Nhấn [A] trên 'Quét mới' để tìm lại.";
            draw_string_centered(renderer, empty_msg, 320, (int)(240 + anim_window_offset_y + 0.5f), 1, UITheme::TEXT_MUTED);
        } else {
            SDL_Rect clip_rect = { 46, (int)(86 + anim_window_offset_y + 0.5f), 548, 320 };
            SDL_RenderSetClipRect(renderer, &clip_rect);

            int item_height = 44;
            int num_items = std::min(100, (int)c_cheatCandidates.size());

            for (int i = 0; i < num_items; i++) {
                int item_y = (int)(90 + (i - anim_cheat_scroll) * item_height + anim_window_offset_y + 0.5f);
                bool is_visible = (item_y + item_height >= (int)(78 + anim_window_offset_y) && item_y <= (int)(415 + anim_window_offset_y));
                if (!is_visible) continue;

                SDL_Rect item_rect = { 54, item_y, 532, item_height - 6 };
                bool is_sel = (i == c_cheatSelectedIndex && !c_cheatFilterEditing);

                if (is_sel) {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 20, 48, 80, 255 });
                    ui_draw_rounded_border(renderer, item_rect, 6, UITheme::ACCENT_CYAN);
                    SDL_Rect pill = { item_rect.x + 3, item_rect.y + 4, 4, item_rect.h - 8 };
                    ui_draw_rounded_box(renderer, pill, 2, UITheme::ACCENT_CYAN);
                } else {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 18, 24, 36, 255 });
                    ui_draw_rounded_border(renderer, item_rect, 6, SDL_Color{ 35, 46, 68, 255 });
                }

                // Display: [b]/[s]/[i] class_name.fieldName
                std::string tag = c_cheatCandidates[i].type_tag.empty() ? "i" : c_cheatCandidates[i].type_tag;
                std::string fname = "[" + tag + "] " + (c_cheatCandidates[i].class_name.empty()
                    ? c_cheatCandidates[i].name
                    : (c_cheatCandidates[i].class_name + "." + c_cheatCandidates[i].name));
                SDL_Color name_col = is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_PRIMARY;
                draw_string(renderer, fname, 68, item_y + 12, 1, name_col);

                // Value
                bool is_changed = (c_cheatCandidates[i].value != c_cheatCandidates[i].orig_value);
                std::string val_str = std::to_string(c_cheatCandidates[i].value);
                if (is_sel) {
                    val_str = "< " + val_str + " >";
                }
                SDL_Color val_col = is_changed ? UITheme::ACCENT_GOLD : (is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_SECONDARY);
                int val_w = get_string_width(renderer, val_str, 1);
                draw_string(renderer, val_str, item_rect.x + item_rect.w - val_w - 20, item_y + 12, 1, val_col);
            }

            if (num_items > 7) {
                ui_draw_scrollbar(renderer, 590, (int)(90 + anim_window_offset_y + 0.5f), 312, num_items, 7, anim_cheat_scroll);
            }

            SDL_RenderSetClipRect(renderer, NULL);
        }

        // In-menu toast notification
        if (SDL_GetTicks() < c_cheatToastTime && !c_cheatToastMsg.empty()) {
            SDL_Rect toast_rect = { 140, (int)(368 + anim_window_offset_y + 0.5f), 360, 32 };
            ui_draw_rounded_box(renderer, toast_rect, 6, SDL_Color{ 10, 40, 30, 240 });
            ui_draw_rounded_border(renderer, toast_rect, 6, UITheme::ACCENT_GREEN);
            draw_string_centered(renderer, c_cheatToastMsg, 320, (int)(376 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_GREEN);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        if (c_cheatFilterEditing) {
            if (c_cheatScanMode == CHEAT_SCAN_EXACT) {
                ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu", 40, footer_y);
                ui_draw_keycap_hint(renderer, "A", "Gõ số & Lọc", 210, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "B", "Hủy", 495, footer_y, UITheme::ACCENT_RED);
            } else {
                ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu lọc", 40, footer_y);
                ui_draw_keycap_hint(renderer, "A", "Thực hiện lọc ngay", 210, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "B", "Hủy", 495, footer_y, UITheme::ACCENT_RED);
            }
        } else if (c_cheatSelectedIndex < 0) {
            ui_draw_keycap_hint(renderer, "Trái/Phải", "Chọn nút", 40, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Thực hiện", 210, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "Xuống", "Danh sách", 365, footer_y);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
        } else {
            ui_draw_keycap_hint(renderer, "A", "Sửa số", 25, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "Lên/Xuống", "Chọn", 130, footer_y);
            ui_draw_keycap_hint(renderer, "L1/R1", "Trang", 240, footer_y);
            ui_draw_keycap_hint(renderer, "Lên", "Quét", 425, footer_y, UITheme::ACCENT_GOLD);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 520, footer_y);
        }
    }

    if (c_cheatCalcActive) {
        draw_cheat_calculator_modal(renderer);
    }
}

inline void open_cheat_calculator(CheatCalcContext ctx, int initial_val, int editing_idx = -1) {
    c_cheatCalcActive = true;
    c_cheatCalcContext = ctx;
    c_cheatCalcEditingIndex = editing_idx;
    c_cheatCalcStr = std::to_string(initial_val);
    c_cheatCalcRow = 0;
    c_cheatCalcCol = 1;
}

inline void commit_cheat_calc_value() {
    try {
        int val = std::stoi(c_cheatCalcStr.empty() ? "0" : c_cheatCalcStr);
        if (c_cheatCalcContext == CALC_CTX_FIRST_SCAN) {
            c_cheatTargetValue = val;
            c_cheatCalcActive = false;
            execute_first_scan(CHEAT_SCAN_EXACT, c_cheatTargetValue);
            return;
        } else if (c_cheatCalcContext == CALC_CTX_NEXT_SCAN) {
            c_cheatTargetValue = val;
            c_cheatCalcActive = false;
            execute_next_scan(CHEAT_SCAN_EXACT, c_cheatTargetValue);
            return;
        } else {
            if (c_cheatCalcEditingIndex >= 0 && c_cheatCalcEditingIndex < (int)c_cheatCandidates.size()) {
                c_cheatCandidates[c_cheatCalcEditingIndex].value = val;
                apply_cheat_field(c_cheatCalcEditingIndex);
            }
        }
    } catch (...) {}
    c_cheatCalcActive = false;
}

inline void draw_cheat_calculator_modal(SDL_Renderer* renderer) {
    if (!c_cheatCalcActive) return;

    // 1. Semi-transparent backdrop overlay
    SDL_Rect backdrop = { 0, 0, 640, 480 };
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 195);
    SDL_RenderFillRect(renderer, &backdrop);

    // 2. Modal Window Frame (320x356 Centered)
    SDL_Rect modal = { 160, 60, 320, 356 };
    ui_draw_rounded_box(renderer, modal, 10, SDL_Color{ 16, 22, 34, 255 });
    ui_draw_rounded_border(renderer, modal, 10, UITheme::ACCENT_CYAN);

    // Title Bar & Context Subtitle
    SDL_Rect header_rect = { modal.x + 8, modal.y + 8, modal.w - 16, 26 };
    ui_draw_rounded_box(renderer, header_rect, 6, SDL_Color{ 24, 34, 52, 255 });

    std::string title_text = "CHỈNH SỬA GIÁ TRỊ";
    std::string sub_desc = "";

    if (c_cheatCalcContext == CALC_CTX_FIRST_SCAN) {
        title_text = "NHẬP GIÁ TRỊ CẦN TÌM";
        sub_desc = "Quét mới: Tìm giá trị số chính xác (=)";
    } else if (c_cheatCalcContext == CALC_CTX_NEXT_SCAN) {
        title_text = "NHẬP GIÁ TRỊ LỌC TIẾP";
        sub_desc = "Lọc tiếp: Tìm giá trị số chính xác (=)";
    } else {
        title_text = "CHỈNH SỬA GIÁ TRỊ";
        sub_desc = "Biến: ";
        if (c_cheatCalcEditingIndex >= 0 && c_cheatCalcEditingIndex < (int)c_cheatCandidates.size()) {
            const auto& item = c_cheatCandidates[c_cheatCalcEditingIndex];
            std::string tag = item.type_tag.empty() ? "i" : item.type_tag;
            sub_desc += "[" + tag + "] " + (item.class_name.empty() ? item.name : (item.class_name + "." + item.name));
        }
        if (sub_desc.length() > 32) {
            sub_desc = sub_desc.substr(0, 29) + "...";
        }
    }

    draw_string_centered(renderer, title_text, modal.x + modal.w / 2, header_rect.y + 5, 1, UITheme::ACCENT_GOLD);
    draw_string(renderer, sub_desc, modal.x + 16, modal.y + 38, 1, UITheme::TEXT_SECONDARY);

    // 3. LCD Screen (Current editing value)
    SDL_Rect lcd_rect = { modal.x + 14, modal.y + 58, modal.w - 28, 42 };
    ui_draw_rounded_box(renderer, lcd_rect, 6, SDL_Color{ 8, 14, 22, 255 });
    ui_draw_rounded_border(renderer, lcd_rect, 6, UITheme::ACCENT_CYAN);

    std::string disp_val = c_cheatCalcStr;
    if (disp_val.empty()) disp_val = "0";
    int val_w = get_string_width(renderer, disp_val, 2);
    int val_x = lcd_rect.x + lcd_rect.w - val_w - 14;
    int val_y = lcd_rect.y + 11;
    draw_string(renderer, disp_val, val_x, val_y, 2, UITheme::ACCENT_CYAN);

    // 4. Calculator Keypad Grid (4 rows x 3 columns)
    // Row 0: [ ⌫ ]  [ 0 ]  [ ✔ ]
    // Row 1: [ 1 ]  [ 2 ]  [ 3 ]
    // Row 2: [ 4 ]  [ 5 ]  [ 6 ]
    // Row 3: [ 7 ]  [ 8 ]  [ 9 ]
    static const char* KEY_LABELS[4][3] = {
        { "⌫", "0", "✔" },
        { "1", "2", "3" },
        { "4", "5", "6" },
        { "7", "8", "9" }
    };

    int key_w = 84;
    int key_h = 42;
    int gap_x = 14;
    int gap_y = 10;
    int start_x = modal.x + 20;
    int start_y = modal.y + 110;

    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 3; c++) {
            int kx = start_x + c * (key_w + gap_x);
            int ky = start_y + r * (key_h + gap_y);
            SDL_Rect krect = { kx, ky, key_w, key_h };
            bool is_sel = (c_cheatCalcRow == r && c_cheatCalcCol == c);

            SDL_Color bg_col = SDL_Color{ 24, 32, 48, 255 };
            SDL_Color border_col = UITheme::CARD_BORDER;
            SDL_Color txt_col = UITheme::TEXT_PRIMARY;

            if (r == 0 && c == 0) {
                // Backspace (⌫)
                if (is_sel) {
                    bg_col = SDL_Color{ 80, 24, 24, 255 };
                    border_col = UITheme::ACCENT_RED;
                    txt_col = UITheme::ACCENT_RED;
                } else {
                    bg_col = SDL_Color{ 38, 22, 26, 255 };
                    border_col = SDL_Color{ 70, 35, 40, 255 };
                    txt_col = SDL_Color{ 255, 130, 130, 255 };
                }
            } else if (r == 0 && c == 2) {
                // Confirm (✔)
                if (is_sel) {
                    bg_col = SDL_Color{ 20, 75, 45, 255 };
                    border_col = UITheme::ACCENT_GREEN;
                    txt_col = UITheme::ACCENT_GREEN;
                } else {
                    bg_col = SDL_Color{ 18, 38, 28, 255 };
                    border_col = SDL_Color{ 35, 70, 50, 255 };
                    txt_col = SDL_Color{ 100, 230, 150, 255 };
                }
            } else {
                // Digits (0..9)
                if (is_sel) {
                    bg_col = SDL_Color{ 24, 60, 100, 255 };
                    border_col = UITheme::ACCENT_GOLD;
                    txt_col = UITheme::ACCENT_GOLD;
                }
            }

            ui_draw_rounded_box(renderer, krect, 6, bg_col);
            ui_draw_rounded_border(renderer, krect, 6, border_col);

            int cx = krect.x + krect.w / 2;
            int cy = krect.y + krect.h / 2;

            if (r == 0 && c == 0) {
                // Vẽ icon Xóa (⌫ - Backspace) dạng vector
                SDL_SetRenderDrawColor(renderer, txt_col.r, txt_col.g, txt_col.b, 255);
                for (int t = 0; t <= 1; t++) {
                    SDL_RenderDrawLine(renderer, cx - 13, cy + t, cx - 5, cy - 8 + t);
                    SDL_RenderDrawLine(renderer, cx - 13, cy - t, cx - 5, cy + 8 - t);
                    SDL_RenderDrawLine(renderer, cx - 5, cy - 8 + t, cx + 12, cy - 8 + t);
                    SDL_RenderDrawLine(renderer, cx - 5, cy + 8 - t, cx + 12, cy + 8 - t);
                    SDL_RenderDrawLine(renderer, cx + 12 - t, cy - 8, cx + 12 - t, cy + 8);
                }
                for (int t = 0; t <= 1; t++) {
                    SDL_RenderDrawLine(renderer, cx - 1 + t, cy - 4, cx + 7 + t, cy + 4);
                    SDL_RenderDrawLine(renderer, cx - 1 + t, cy + 4, cx + 7 + t, cy - 4);
                }
            } else if (r == 0 && c == 2) {
                // Vẽ icon Xác nhận (✔ - Checkmark) dạng vector
                SDL_SetRenderDrawColor(renderer, txt_col.r, txt_col.g, txt_col.b, 255);
                for (int t = -1; t <= 1; t++) {
                    SDL_RenderDrawLine(renderer, cx - 8, cy - 1 + t, cx - 2, cy + 6 + t);
                    SDL_RenderDrawLine(renderer, cx - 2, cy + 6 + t, cx + 9, cy - 6 + t);
                }
            } else {
                draw_string_centered(renderer, KEY_LABELS[r][c], cx, krect.y + 12, 1, txt_col);
            }
        }
    }

    // 5. Footer Shortcuts hint bar
    int hint_y = modal.y + modal.h - 30;
    ui_draw_keycap_hint(renderer, "A", "Chọn", modal.x + 16, hint_y, UITheme::ACCENT_CYAN);
    ui_draw_keycap_hint(renderer, "B", "Hủy", modal.x + 92, hint_y, UITheme::ACCENT_RED);
    ui_draw_keycap_hint(renderer, "X", "+1", modal.x + 162, hint_y, UITheme::ACCENT_GOLD);
    ui_draw_keycap_hint(renderer, "Y", "-1", modal.x + 232, hint_y, UITheme::ACCENT_PURPLE);
}

inline void handle_cheat_calc_action(MenuAction act) {
    if (!c_cheatCalcActive) return;

    if (act == ACT_UP) {
        c_cheatCalcRow = (c_cheatCalcRow - 1 + 4) % 4;
    } else if (act == ACT_DOWN) {
        c_cheatCalcRow = (c_cheatCalcRow + 1) % 4;
    } else if (act == ACT_LEFT) {
        c_cheatCalcCol = (c_cheatCalcCol - 1 + 3) % 3;
    } else if (act == ACT_RIGHT) {
        c_cheatCalcCol = (c_cheatCalcCol + 1) % 3;
    } else if (act == ACT_ACTION_X) {
        // Phím X: Tăng 1
        try {
            long long v = std::stoll(c_cheatCalcStr.empty() ? "0" : c_cheatCalcStr);
            v += 1;
            c_cheatCalcStr = std::to_string(v);
        } catch (...) {}
    } else if (act == ACT_ACTION_Y) {
        // Phím Y: Giảm 1
        try {
            long long v = std::stoll(c_cheatCalcStr.empty() ? "0" : c_cheatCalcStr);
            v -= 1;
            c_cheatCalcStr = std::to_string(v);
        } catch (...) {}
    } else if (act == ACT_PAGE_UP) {
        // L1: Tăng nhanh 100
        try {
            long long v = std::stoll(c_cheatCalcStr.empty() ? "0" : c_cheatCalcStr);
            v += 100;
            c_cheatCalcStr = std::to_string(v);
        } catch (...) {}
    } else if (act == ACT_PAGE_DOWN) {
        // R1: Giảm nhanh 100
        try {
            long long v = std::stoll(c_cheatCalcStr.empty() ? "0" : c_cheatCalcStr);
            v -= 100;
            c_cheatCalcStr = std::to_string(v);
        } catch (...) {}
    } else if (act == ACT_BACK) {
        // Phím B: Hủy bỏ
        c_cheatCalcActive = false;
    } else if (act == ACT_SELECT) {
        // Phím A: Chọn nút đang highlight trên lưới phím
        if (c_cheatCalcRow == 0 && c_cheatCalcCol == 0) {
            // Phím Xóa (⌫)
            if (c_cheatCalcStr.length() > 1) {
                if (c_cheatCalcStr.length() == 2 && c_cheatCalcStr[0] == '-') {
                    c_cheatCalcStr = "0";
                } else {
                    c_cheatCalcStr.pop_back();
                }
            } else {
                c_cheatCalcStr = "0";
            }
        } else if (c_cheatCalcRow == 0 && c_cheatCalcCol == 1) {
            // Phím số 0
            if (c_cheatCalcStr != "0" && c_cheatCalcStr.length() < 10) {
                c_cheatCalcStr += "0";
            }
        } else if (c_cheatCalcRow == 0 && c_cheatCalcCol == 2) {
            // Phím Xác nhận (✔)
            commit_cheat_calc_value();
        } else if (c_cheatCalcRow >= 1) {
            // Hàng 1: 1, 2, 3
            // Hàng 2: 4, 5, 6
            // Hàng 3: 7, 8, 9
            int digit = (c_cheatCalcRow - 1) * 3 + c_cheatCalcCol + 1;
            char d_char = '0' + digit;
            if (c_cheatCalcStr == "0") {
                c_cheatCalcStr = std::string(1, d_char);
            } else if (c_cheatCalcStr == "-0") {
                c_cheatCalcStr = std::string("-") + d_char;
            } else if (c_cheatCalcStr.length() < 10) {
                c_cheatCalcStr += d_char;
            }
        }
    } else if (act == ACT_APPLY) {
        // Phím Start: Xác nhận nhanh
        commit_cheat_calc_value();
    }
}
