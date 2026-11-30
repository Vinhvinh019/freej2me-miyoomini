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

struct RmsCheatField {
    std::string full_id;    // "StoreName#RecID@Offset"
    std::string store_name; // "StoreName"
    int rec_id;             // 1
    int offset;             // 24
    std::string type_tag;   // "4be", "4le", "2be", "2le", "1b"
    int value;
    int orig_value;
};

static std::vector<RmsCheatField> c_allRmsCheatFields;    // Fresh snapshot from Java
static std::vector<RmsCheatField> c_rmsCheatCandidates;   // Narrowed down search results
static int c_rmsCheatTotalMemoryFields = 0;
static int c_rmsCheatScanCount = 0;                       // 0: First Scan, 1+: Next Scan
static bool c_rmsCheatFilterEditing = false;
static int c_rmsCheatTargetValue = 0;
static int c_rmsCheatSelectedIndex = 0;
static int c_rmsCheatScanMode = 0;                        // 0: Exact, 1: Inc, 2: Dec, 3: Changed, 4: Unchanged, 5: FuzzyInit
static int c_rmsCheatTypeFilter = 0;                      // 0: Tất cả (1-4B), 1: 4 Bytes (Int), 2: 2 Bytes (Short), 3: 1 Byte (Byte)
static float anim_rms_cheat_scroll = 0.0f;
static Uint32 c_rmsCheatToastTime = 0;
static std::string c_rmsCheatToastMsg = "";

inline bool fetch_rms_from_java() {
    c_allRmsCheatFields.clear();
    remove("/tmp/freej2me_rms_fields");
    remove("/tmp/freej2me_rms_fields.tmp");
    sendCommandToJava(0x18, 0); // CMD_RMS_CHEAT_GET_FIELDS

    int waited = 0;
    while (access("/tmp/freej2me_rms_fields", F_OK) != 0 && waited < 1200) {
        SDL_Delay(25);
        waited += 25;
    }
    SDL_Delay(15);

    FILE* f = fopen("/tmp/freej2me_rms_fields", "r");
    if (!f) return false;

    char line[512];
    if (fgets(line, sizeof(line), f)) {
        c_rmsCheatTotalMemoryFields = atoi(line);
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
            std::string type_tag = "4be";
            int val = 0;
            if (p_pipe2) {
                *p_pipe2 = 0;
                val = atoi(p_pipe + 1);
                type_tag = p_pipe2 + 1;
            } else {
                val = atoi(p_pipe + 1);
            }

            std::string store_name = "";
            int rec_id = 1;
            int offset = 0;

            char* p_hash = strchr(line, '#');
            if (p_hash) {
                *p_hash = 0;
                store_name = line;
                char* p_at = strchr(p_hash + 1, '@');
                if (p_at) {
                    *p_at = 0;
                    rec_id = atoi(p_hash + 1);
                    offset = atoi(p_at + 1);
                } else {
                    rec_id = atoi(p_hash + 1);
                }
            }

            RmsCheatField cf;
            cf.full_id = full_id;
            cf.store_name = store_name;
            cf.rec_id = rec_id;
            cf.offset = offset;
            cf.type_tag = type_tag;
            cf.value = val;
            cf.orig_value = val;
            c_allRmsCheatFields.push_back(cf);
        }
    }
    fclose(f);
    if (c_rmsCheatTotalMemoryFields == 0) {
        c_rmsCheatTotalMemoryFields = (int)c_allRmsCheatFields.size();
    }
    return true;
}

inline void on_open_rms_cheat_menu() {
    c_rmsCheatToastTime = 0;
    fetch_rms_from_java();

    if (c_rmsCheatScanCount == 0) {
        c_rmsCheatCandidates.clear();
        c_rmsCheatFilterEditing = false;
        c_rmsCheatSelectedIndex = 0;
        c_rmsCheatScanMode = 0;
        c_rmsCheatTargetValue = 0;
        c_rmsCheatTypeFilter = 0;
    } else {
        std::map<std::string, int> mem_map;
        for (const auto& item : c_allRmsCheatFields) {
            mem_map[item.full_id + ":" + item.type_tag] = item.value;
        }
        for (auto& cand : c_rmsCheatCandidates) {
            auto it = mem_map.find(cand.full_id + ":" + cand.type_tag);
            if (it != mem_map.end()) {
                cand.value = it->second;
            }
        }
        c_rmsCheatFilterEditing = false;
        if (c_rmsCheatSelectedIndex >= (int)c_rmsCheatCandidates.size()) {
            c_rmsCheatSelectedIndex = c_rmsCheatCandidates.empty() ? -1 : ((int)c_rmsCheatCandidates.size() - 1);
        }
    }
    anim_rms_cheat_scroll = (float)std::max(0, c_rmsCheatSelectedIndex);
}

inline void load_rms_cheat_fields() {
    on_open_rms_cheat_menu();
}

inline bool match_rms_type_filter(const std::string& tag, int filter_mode) {
    if (filter_mode == 0) return true; // Tất cả (1-4B)
    if (filter_mode == 1) return (tag == "4be" || tag == "4le"); // 4 Bytes
    if (filter_mode == 2) return (tag == "2be" || tag == "2le"); // 2 Bytes
    if (filter_mode == 3) return (tag == "1b");                   // 1 Byte
    return true;
}

inline void execute_first_rms_scan(int mode, int target_val, int type_filter = 0) {
    c_rmsCheatCandidates.clear();
    if (mode == 5) { // Fuzzy Init
        for (const auto& item : c_allRmsCheatFields) {
            if (match_rms_type_filter(item.type_tag, type_filter)) {
                c_rmsCheatCandidates.push_back(item);
            }
        }
        c_rmsCheatScanCount = 1;
        c_rmsCheatFilterEditing = false;
        c_rmsCheatSelectedIndex = c_rmsCheatCandidates.empty() ? -1 : 0;
        anim_rms_cheat_scroll = 0.0f;
        c_rmsCheatToastMsg = "Quét mờ: Đã lưu mốc " + std::to_string(c_rmsCheatCandidates.size()) + " vị trí RMS";
        c_rmsCheatToastTime = SDL_GetTicks() + 2500;
        return;
    }
    for (const auto& item : c_allRmsCheatFields) {
        if (match_rms_type_filter(item.type_tag, type_filter) && item.value == target_val) {
            c_rmsCheatCandidates.push_back(item);
        }
    }
    c_rmsCheatScanCount = 1;
    c_rmsCheatFilterEditing = false;
    c_rmsCheatSelectedIndex = c_rmsCheatCandidates.empty() ? -1 : 0;
    anim_rms_cheat_scroll = 0.0f;
    c_rmsCheatToastMsg = "Tìm mới: " + std::to_string(c_rmsCheatCandidates.size()) + " vị trí (= " + std::to_string(target_val) + ")";
    c_rmsCheatToastTime = SDL_GetTicks() + 2500;
}

inline void execute_first_rms_scan(int target_val) {
    execute_first_rms_scan(0, target_val, c_rmsCheatTypeFilter);
}

inline void execute_next_rms_scan(int mode, int target_val) {
    fetch_rms_from_java();
    std::map<std::string, int> mem_map;
    for (const auto& item : c_allRmsCheatFields) {
        mem_map[item.full_id + ":" + item.type_tag] = item.value;
    }

    std::vector<RmsCheatField> narrowed;
    for (auto& cand : c_rmsCheatCandidates) {
        auto it = mem_map.find(cand.full_id + ":" + cand.type_tag);
        int current_val = (it != mem_map.end()) ? it->second : cand.value;
        int prev_val = cand.orig_value;

        bool match = false;
        if (mode == 0) { // Exact
            match = (current_val == target_val);
        } else if (mode == 1) { // Increased
            match = (current_val > prev_val);
        } else if (mode == 2) { // Decreased
            match = (current_val < prev_val);
        } else if (mode == 3) { // Changed
            match = (current_val != prev_val);
        } else if (mode == 4) { // Unchanged
            match = (current_val == prev_val);
        }

        if (match) {
            cand.value = current_val;
            cand.orig_value = current_val;
            narrowed.push_back(cand);
        }
    }
    c_rmsCheatCandidates = narrowed;
    c_rmsCheatScanCount++;
    c_rmsCheatFilterEditing = false;
    c_rmsCheatSelectedIndex = c_rmsCheatCandidates.empty() ? -1 : 0;
    anim_rms_cheat_scroll = 0.0f;

    std::string mode_str = "";
    if (mode == 0) mode_str = "= " + std::to_string(target_val);
    else if (mode == 1) mode_str = "Đã tăng (+)";
    else if (mode == 2) mode_str = "Đã giảm (-)";
    else if (mode == 3) mode_str = "Đã đổi (≠)";
    else if (mode == 4) mode_str = "Không đổi (=)";

    c_rmsCheatToastMsg = "Lọc (" + mode_str + "): Còn " + std::to_string(c_rmsCheatCandidates.size()) + " vị trí RMS";
    c_rmsCheatToastTime = SDL_GetTicks() + 2500;
}

inline void execute_next_rms_scan(int target_val) {
    execute_next_rms_scan(0, target_val);
}

inline void reset_rms_cheat_search() {
    c_rmsCheatScanCount = 0;
    c_rmsCheatFilterEditing = false;
    c_rmsCheatCandidates.clear();
    c_rmsCheatSelectedIndex = 0;
    c_rmsCheatScanMode = 0;
    anim_rms_cheat_scroll = 0.0f;
    c_rmsCheatToastMsg = "Đã đặt lại tìm kiếm RMS (New Scan)";
    c_rmsCheatToastTime = SDL_GetTicks() + 2000;
}

inline void apply_rms_cheat_field(int index) {
    if (index >= 0 && index < (int)c_rmsCheatCandidates.size()) {
        FILE* f = fopen("/tmp/freej2me_rms_set", "w");
        if (f) {
            fprintf(f, "%s|%d|%s\n", c_rmsCheatCandidates[index].full_id.c_str(),
                    c_rmsCheatCandidates[index].value,
                    c_rmsCheatCandidates[index].type_tag.c_str());
            fclose(f);
            sendCommandToJava(0x19, 0); // CMD_RMS_CHEAT_SET_FIELD
            c_rmsCheatCandidates[index].orig_value = c_rmsCheatCandidates[index].value;
            for (auto& item : c_allRmsCheatFields) {
                if (item.full_id == c_rmsCheatCandidates[index].full_id &&
                    item.type_tag == c_rmsCheatCandidates[index].type_tag) {
                    item.value = c_rmsCheatCandidates[index].value;
                    item.orig_value = c_rmsCheatCandidates[index].value;
                    break;
                }
            }
            std::string disp_name = c_rmsCheatCandidates[index].store_name + "#" +
                                    std::to_string(c_rmsCheatCandidates[index].rec_id) + "@" +
                                    std::to_string(c_rmsCheatCandidates[index].offset);
            c_rmsCheatToastMsg = "Đã lưu vào RMS: " + disp_name + " = " + std::to_string(c_rmsCheatCandidates[index].value);
            c_rmsCheatToastTime = SDL_GetTicks() + 2500;
        }
    }
}

inline void draw_rms_cheat_menu_ui(SDL_Renderer* renderer, SDL_Rect menu_box, float anim_window_offset_y) {
    std::string win_title = (c_rmsCheatScanCount == 0)
        ? "CHEAT RMS (TÌM TRONG FILE LƯU)"
        : ("CHEAT RMS (LẦN QUÉT RMS: " + std::to_string(c_rmsCheatScanCount) + ")");

    std::string badge;
    if (c_rmsCheatScanCount == 0) {
        badge = "Dữ liệu RMS: " + std::to_string(c_rmsCheatTotalMemoryFields) + " Biến";
    } else {
        badge = "Khớp: " + std::to_string(c_rmsCheatCandidates.size()) + " Vị trí";
        if (c_rmsCheatCandidates.size() > 100) badge += " (Hiện 100)";
    }
    ui_draw_window_frame(renderer, menu_box, win_title, badge);

    if (c_rmsCheatScanCount == 0) {
        SDL_Rect first_box = { 44, (int)(48 + anim_window_offset_y + 0.5f), 552, 360 };
        ui_draw_rounded_box(renderer, first_box, 10, SDL_Color{ 14, 20, 32, 255 });
        ui_draw_rounded_border(renderer, first_box, 10, UITheme::CARD_BORDER);

        draw_string_centered(renderer, "NHẬP GIÁ TRỊ CẦN TÌM TRONG FILE LƯU RMS", 320, first_box.y + 30, 1, UITheme::ACCENT_GOLD);

        SDL_Rect val_card = { 130, first_box.y + 70, 380, 62 };
        ui_draw_rounded_box(renderer, val_card, 8, SDL_Color{ 24, 38, 56, 255 });
        ui_draw_rounded_border(renderer, val_card, 8, UITheme::ACCENT_CYAN);
        
        std::string val_str = "";
        std::string mode_desc = "";
        if (c_rmsCheatScanMode == 0) {
            val_str = "< = " + std::to_string(c_rmsCheatTargetValue) + " >";
            mode_desc = "Chế độ: Tìm giá trị số cụ thể trong file save";
        } else {
            val_str = "< ✦ Quét mờ toàn bộ RMS >";
            mode_desc = "Chế độ: Lưu snapshot file save hiện tại để lọc Tăng/Giảm";
        }
        draw_string_centered(renderer, val_str, 320, val_card.y + 22, 1, UITheme::ACCENT_CYAN);

        // Type filter switcher
        std::string type_lbl = "Kích thước biến (L1/R1): ";
        if (c_rmsCheatTypeFilter == 0) type_lbl += "[ Tất cả (1-4 Bytes) ]";
        else if (c_rmsCheatTypeFilter == 1) type_lbl += "[ 4 Bytes (Int32) ]";
        else if (c_rmsCheatTypeFilter == 2) type_lbl += "[ 2 Bytes (Int16 Short) ]";
        else if (c_rmsCheatTypeFilter == 3) type_lbl += "[ 1 Byte (Int8 Byte) ]";
        draw_string_centered(renderer, type_lbl, 320, first_box.y + 155, 1, UITheme::ACCENT_GREEN);

        std::string info_str = "Tổng số vị trí byte đọc được từ RMS: " + std::to_string(c_rmsCheatTotalMemoryFields);
        draw_string_centered(renderer, info_str, 320, first_box.y + 195, 1, UITheme::TEXT_PRIMARY);

        draw_string_centered(renderer, mode_desc, 320, first_box.y + 225, 1, UITheme::ACCENT_GOLD);

        std::string guide_str = "Lên/Xuống: Đổi kiểu | L1/R1: Kích thước | [A]: Bắt đầu quét";
        draw_string_centered(renderer, guide_str, 320, first_box.y + 258, 1, UITheme::TEXT_SECONDARY);

        std::string sub_hint = "Quy trình: Lưu game -> Quét lần 1 -> Chơi & Lưu mới -> Lọc tiếp";
        draw_string_centered(renderer, sub_hint, 320, first_box.y + 288, 1, UITheme::TEXT_MUTED);

        if (SDL_GetTicks() < c_rmsCheatToastTime && !c_rmsCheatToastMsg.empty()) {
            SDL_Rect toast_rect = { 140, (int)(368 + anim_window_offset_y + 0.5f), 360, 32 };
            ui_draw_rounded_box(renderer, toast_rect, 6, SDL_Color{ 10, 40, 30, 240 });
            ui_draw_rounded_border(renderer, toast_rect, 6, UITheme::ACCENT_GREEN);
            draw_string_centered(renderer, c_rmsCheatToastMsg, 320, (int)(376 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_GREEN);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        if (c_rmsCheatScanMode == 0) {
            ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu", 15, footer_y);
            ui_draw_keycap_hint(renderer, "Trái/Phải", "±1", 130, footer_y);
            ui_draw_keycap_hint(renderer, "Y/X", "±10K", 215, footer_y);
            ui_draw_keycap_hint(renderer, "L1/R1", "Loại byte", 305, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Quét", 420, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 515, footer_y);
        } else {
            ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu quét", 25, footer_y);
            ui_draw_keycap_hint(renderer, "L1/R1", "Loại byte", 185, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Lưu snapshot RMS", 320, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 515, footer_y);
        }
    } else {
        SDL_Rect filter_bar = { 44, (int)(46 + anim_window_offset_y + 0.5f), 552, 34 };
        if (c_rmsCheatFilterEditing) {
            ui_draw_rounded_box(renderer, filter_bar, 6, SDL_Color{ 38, 34, 16, 255 });
            ui_draw_rounded_border(renderer, filter_bar, 6, UITheme::ACCENT_GOLD);
            std::string flabel = "LỌC RMS (LẦN " + std::to_string(c_rmsCheatScanCount + 1) + "):";
            draw_string(renderer, flabel, filter_bar.x + 14, filter_bar.y + 9, 1, UITheme::ACCENT_GOLD);
            int flabel_w = get_string_width(renderer, flabel, 1);
            
            std::string fval_str = "";
            if (c_rmsCheatScanMode == 0) fval_str = "< = " + std::to_string(c_rmsCheatTargetValue) + " >";
            else if (c_rmsCheatScanMode == 1) fval_str = "< ▲ Đã tăng (+) >";
            else if (c_rmsCheatScanMode == 2) fval_str = "< ▼ Đã giảm (-) >";
            else if (c_rmsCheatScanMode == 3) fval_str = "< ✦ Đã thay đổi (≠) >";
            else if (c_rmsCheatScanMode == 4) fval_str = "< 〓 Không đổi (=) >";

            draw_string(renderer, fval_str, filter_bar.x + 14 + flabel_w + 12, filter_bar.y + 9, 1, UITheme::ACCENT_CYAN);
            draw_string_right(renderer, "A: Quét   B: Hủy", filter_bar.x + filter_bar.w - 14, filter_bar.y + 9, 1, UITheme::TEXT_MUTED);
        } else {
            ui_draw_rounded_box(renderer, filter_bar, 6, SDL_Color{ 16, 22, 34, 255 });
            ui_draw_rounded_border(renderer, filter_bar, 6, UITheme::CARD_BORDER);
            std::string status_lbl = "Lần " + std::to_string(c_rmsCheatScanCount) + ": " + std::to_string(c_rmsCheatCandidates.size()) + " vị trí";
            draw_string(renderer, status_lbl, filter_bar.x + 14, filter_bar.y + 9, 1, UITheme::ACCENT_CYAN);

            SDL_Rect btn_next = { filter_bar.x + filter_bar.w - 248, filter_bar.y + 4, 118, 26 };
            bool sel_next = (c_rmsCheatSelectedIndex == -2);
            if (sel_next) {
                ui_draw_rounded_box(renderer, btn_next, 5, SDL_Color{ 20, 52, 90, 255 });
                ui_draw_rounded_border(renderer, btn_next, 5, UITheme::ACCENT_CYAN);
                draw_string_centered(renderer, "🔍 Lọc tiếp", btn_next.x + btn_next.w / 2, btn_next.y + 6, 1, UITheme::ACCENT_CYAN);
            } else {
                ui_draw_rounded_box(renderer, btn_next, 5, SDL_Color{ 22, 30, 46, 255 });
                ui_draw_rounded_border(renderer, btn_next, 5, UITheme::CARD_BORDER);
                draw_string_centered(renderer, "🔍 Lọc tiếp", btn_next.x + btn_next.w / 2, btn_next.y + 6, 1, UITheme::TEXT_SECONDARY);
            }

            SDL_Rect btn_new = { filter_bar.x + filter_bar.w - 124, filter_bar.y + 4, 118, 26 };
            bool sel_new = (c_rmsCheatSelectedIndex == -1);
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

        SDL_Rect list_area = { 44, (int)(84 + anim_window_offset_y + 0.5f), 552, 324 };
        ui_draw_rounded_box(renderer, list_area, 6, SDL_Color{ 14, 18, 28, 255 });
        ui_draw_rounded_border(renderer, list_area, 6, UITheme::CARD_BORDER);

        if (c_rmsCheatCandidates.empty()) {
            std::string empty_msg = "Không còn vị trí nào khớp giá trị lọc! Nhấn [A] trên 'Quét mới' để tìm lại.";
            draw_string_centered(renderer, empty_msg, 320, (int)(240 + anim_window_offset_y + 0.5f), 1, UITheme::TEXT_MUTED);
        } else {
            SDL_Rect clip_rect = { 46, (int)(86 + anim_window_offset_y + 0.5f), 548, 320 };
            SDL_RenderSetClipRect(renderer, &clip_rect);

            int item_height = 44;
            int num_items = std::min(100, (int)c_rmsCheatCandidates.size());

            for (int i = 0; i < num_items; i++) {
                int item_y = (int)(90 + (i - anim_rms_cheat_scroll) * item_height + anim_window_offset_y + 0.5f);
                bool is_visible = (item_y + item_height >= (int)(78 + anim_window_offset_y) && item_y <= (int)(415 + anim_window_offset_y));
                if (!is_visible) continue;

                SDL_Rect item_rect = { 54, item_y, 532, item_height - 6 };
                bool is_sel = (i == c_rmsCheatSelectedIndex && !c_rmsCheatFilterEditing);

                if (is_sel) {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 20, 48, 80, 255 });
                    ui_draw_rounded_border(renderer, item_rect, 6, UITheme::ACCENT_CYAN);
                    SDL_Rect pill = { item_rect.x + 3, item_rect.y + 4, 4, item_rect.h - 8 };
                    ui_draw_rounded_box(renderer, pill, 2, UITheme::ACCENT_CYAN);
                } else {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 18, 24, 36, 255 });
                    ui_draw_rounded_border(renderer, item_rect, 6, UITheme::CARD_BORDER);
                }

                std::string tag_str = "[" + c_rmsCheatCandidates[i].type_tag + "]";
                draw_string(renderer, tag_str, item_rect.x + 14, item_rect.y + 11, 1, is_sel ? UITheme::ACCENT_GOLD : UITheme::TEXT_MUTED);
                int tag_w = get_string_width(renderer, tag_str, 1);

                std::string loc_str = c_rmsCheatCandidates[i].store_name + " #" +
                                      std::to_string(c_rmsCheatCandidates[i].rec_id) + " (Offset: " +
                                      std::to_string(c_rmsCheatCandidates[i].offset) + ")";
                draw_string(renderer, loc_str, item_rect.x + 14 + tag_w + 10, item_rect.y + 11, 1, is_sel ? UITheme::TEXT_PRIMARY : UITheme::TEXT_SECONDARY);

                std::string val_disp = "< " + std::to_string(c_rmsCheatCandidates[i].value) + " >";
                draw_string_right(renderer, val_disp, item_rect.x + item_rect.w - 16, item_rect.y + 11, 1, is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_PRIMARY);
            }

            SDL_RenderSetClipRect(renderer, NULL);
        }

        if (SDL_GetTicks() < c_rmsCheatToastTime && !c_rmsCheatToastMsg.empty()) {
            SDL_Rect toast_rect = { 140, (int)(368 + anim_window_offset_y + 0.5f), 360, 32 };
            ui_draw_rounded_box(renderer, toast_rect, 6, SDL_Color{ 10, 40, 30, 240 });
            ui_draw_rounded_border(renderer, toast_rect, 6, UITheme::ACCENT_GREEN);
            draw_string_centered(renderer, c_rmsCheatToastMsg, 320, (int)(376 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_GREEN);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        if (c_rmsCheatFilterEditing) {
            if (c_rmsCheatScanMode == 0) {
                ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu", 15, footer_y);
                ui_draw_keycap_hint(renderer, "Trái/Phải", "±1", 140, footer_y);
                ui_draw_keycap_hint(renderer, "L1/R1", "±100", 230, footer_y);
                ui_draw_keycap_hint(renderer, "Y/X", "±10K", 325, footer_y);
                ui_draw_keycap_hint(renderer, "A", "Quét", 420, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "B", "Hủy", 515, footer_y, UITheme::ACCENT_RED);
            } else {
                ui_draw_keycap_hint(renderer, "Lên/Xuống", "Đổi kiểu lọc", 40, footer_y);
                ui_draw_keycap_hint(renderer, "A", "Thực hiện lọc ngay", 240, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "B", "Hủy", 495, footer_y, UITheme::ACCENT_RED);
            }
        } else if (c_rmsCheatSelectedIndex < 0) {
            ui_draw_keycap_hint(renderer, "Trái/Phải", "Chọn nút", 40, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Thực hiện", 210, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "Xuống", "Danh sách", 365, footer_y);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
        } else {
            ui_draw_keycap_hint(renderer, "A", "Lưu vào RMS", 20, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "Trái/Phải", "±1", 140, footer_y);
            ui_draw_keycap_hint(renderer, "L1/R1", "±100", 230, footer_y);
            ui_draw_keycap_hint(renderer, "Y/X", "±10K", 325, footer_y);
            ui_draw_keycap_hint(renderer, "Lên", "Quét", 420, footer_y, UITheme::ACCENT_GOLD);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 515, footer_y);
        }
    }
}
