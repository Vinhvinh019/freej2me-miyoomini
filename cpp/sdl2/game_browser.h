#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <cmath>
#include "ui_renderer.h"
#include "zip_utils.h"
#include "ipc_protocol.h"
#include "crash_logger.h"

extern std::string c_rootPath;
extern float anim_window_offset_y;
extern pthread_mutex_t g_ui_mutex;
extern std::vector<std::string> c_sessionNames;
extern std::vector<int> c_sessionRunInBackground;
extern std::vector<SDL_Texture*> c_sessionTextures;
extern int c_sessionCount;
extern int c_sessionIndex;
extern int c_switcherIndex;
extern void read_freej2me_state();

static bool new_game_menu_active = false;
static bool move_game_dialog_active = false;
static int selected_new_game_idx = 0;
static std::string last_selected_game_name = "";
static std::vector<std::string> new_game_files;
static std::vector<std::string> new_game_names;
static std::vector<SDL_Texture*> new_game_textures;
static std::vector<bool> new_game_icon_requested;
static std::vector<Uint32> new_game_icon_check_time;
static std::vector<Uint32> new_game_icon_request_time;

static float anim_grid_col = 0.0f;
static float anim_grid_row = 0.0f;
static float anim_grid_scroll = 0.0f;

inline void free_new_game_textures() {
    pthread_mutex_lock(&g_ui_mutex);
    for (auto tex : new_game_textures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    new_game_textures.clear();
    new_game_icon_requested.clear();
    new_game_icon_check_time.clear();
    new_game_icon_request_time.clear();
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void scan_new_games(SDL_Renderer* renderer) {
    pthread_mutex_lock(&g_ui_mutex);
    new_game_files.clear();
    new_game_names.clear();
    free_new_game_textures();
    
    read_freej2me_state();

    DIR* dir = nullptr;
    if (!c_rootPath.empty()) {
        dir = opendir(c_rootPath.c_str());
    }
    if (!dir) {
        dir = opendir("/mnt/mmc/ROMS/J2ME");
    }
    if (!dir) {
        dir = opendir(".");
    }
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            std::string name = entry->d_name;
            if (name.length() > 4 && name.substr(name.length() - 4) == ".jar") {
                new_game_files.push_back(name);
            }
        }
        closedir(dir);
    }
    
    std::sort(new_game_files.begin(), new_game_files.end());
    for (const auto& file : new_game_files) {
        new_game_names.push_back(file.substr(0, file.length() - 4));
    }

    new_game_textures.resize(new_game_names.size(), nullptr);
    new_game_icon_requested.resize(new_game_names.size(), false);
    new_game_icon_check_time.resize(new_game_names.size(), 0);
    new_game_icon_request_time.resize(new_game_names.size(), 0);
    pthread_mutex_unlock(&g_ui_mutex);
}

enum MoveDialogItemType {
    MOVE_ITEM_RENAME,
    MOVE_ITEM_FOLDER
};

struct MoveDialogItem {
    MoveDialogItemType type;
    std::string display_label;
    std::string target_path; // New filename for RENAME or folder path for FOLDER
};

static int selected_folder_idx = 0;
static int move_target_game_idx = -1;
static std::string move_target_game_name = "";
static MidletInfo move_target_midlet_info;
static std::vector<MoveDialogItem> move_dialog_items;

inline bool move_game_file_exists(const std::string& path) {
    struct stat st;
    return (stat(path.c_str(), &st) == 0);
}

inline bool move_file(const std::string& src, const std::string& dst) {
    if (rename(src.c_str(), dst.c_str()) == 0) {
        return true;
    }
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;
    FILE* out = fopen(dst.c_str(), "wb");
    if (!out) {
        fclose(in);
        return false;
    }
    char buf[8192];
    size_t bytes;
    while ((bytes = fread(buf, 1, sizeof(buf), in)) > 0) {
        fwrite(buf, 1, bytes, out);
    }
    fclose(in);
    fclose(out);
    remove(src.c_str());
    return true;
}

inline void open_move_game_dialog(int target_idx) {
    pthread_mutex_lock(&g_ui_mutex);
    if (target_idx < 0 || target_idx >= (int)new_game_files.size()) {
        pthread_mutex_unlock(&g_ui_mutex);
        return;
    }

    move_target_game_idx = target_idx;
    move_target_game_name = new_game_names[target_idx];
    move_dialog_items.clear();
    selected_folder_idx = 0;

    std::string root = c_rootPath;
    if (root.empty()) root = "/mnt/mmc/ROMS/J2ME";
    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) root.pop_back();

    std::string current_jar = root + "/" + new_game_files[target_idx];
    if (extract_midlet_info_from_jar(current_jar, move_target_midlet_info) && !move_target_midlet_info.name.empty()) {
        std::string raw_name = move_target_midlet_info.name;
        std::string sanitized = "";
        for (char c : raw_name) {
            if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') continue;
            sanitized += c;
        }
        while (!sanitized.empty() && (sanitized.front() == ' ' || sanitized.front() == '.')) sanitized.erase(sanitized.begin());
        while (!sanitized.empty() && (sanitized.back() == ' ' || sanitized.back() == '.')) sanitized.pop_back();

        if (!sanitized.empty() && sanitized != move_target_game_name) {
            MoveDialogItem item;
            item.type = MOVE_ITEM_RENAME;
            item.display_label = "[ĐỔI TÊN] -> " + sanitized;
            item.target_path = sanitized + ".jar";
            move_dialog_items.push_back(item);
        }
    }

    std::string base_dir = "/mnt/mmc/ROMS/J2ME";
    if (root.find("/mnt/sdcard/ROMS/J2ME") == 0) base_dir = "/mnt/sdcard/ROMS/J2ME";
    else if (root.find("/mnt/union/ROMS/J2ME") == 0) base_dir = "/mnt/union/ROMS/J2ME";

    if (root != base_dir) {
        MoveDialogItem item;
        item.type = MOVE_ITEM_FOLDER;
        item.display_label = "[THƯ MỤC GỐC] J2ME/";
        item.target_path = base_dir;
        move_dialog_items.push_back(item);
    }

    DIR* dir = opendir(base_dir.c_str());
    if (dir) {
        struct dirent* entry;
        std::vector<std::string> subfolders;
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_type == DT_DIR) {
                std::string fname = entry->d_name;
                if (fname == "." || fname == ".." || fname == ".rms") continue;
                subfolders.push_back(fname);
            }
        }
        closedir(dir);
        std::sort(subfolders.begin(), subfolders.end());

        for (const auto& folder : subfolders) {
            std::string full_folder = base_dir + "/" + folder;
            if (full_folder != root) {
                MoveDialogItem item;
                item.type = MOVE_ITEM_FOLDER;
                item.display_label = "[THƯ MỤC] " + folder + "/";
                item.target_path = full_folder;
                move_dialog_items.push_back(item);
            }
        }
    }

    move_game_dialog_active = true;
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void execute_move_game() {
    pthread_mutex_lock(&g_ui_mutex);
    if (!move_game_dialog_active || move_target_game_idx < 0 || move_target_game_idx >= (int)new_game_files.size()) {
        move_game_dialog_active = false;
        pthread_mutex_unlock(&g_ui_mutex);
        return;
    }

    if (selected_folder_idx < 0 || selected_folder_idx >= (int)move_dialog_items.size()) {
        move_game_dialog_active = false;
        pthread_mutex_unlock(&g_ui_mutex);
        return;
    }

    MoveDialogItem item = move_dialog_items[selected_folder_idx];
    move_game_dialog_active = false;

    std::string root = c_rootPath;
    if (root.empty()) root = "/mnt/mmc/ROMS/J2ME";
    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) root.pop_back();

    std::string filename = new_game_files[move_target_game_idx];
    std::string game_name = new_game_names[move_target_game_idx];
    std::string src_dir = root;

    if (item.type == MOVE_ITEM_RENAME) {
        std::string new_filename = item.target_path;
        std::string new_game_name = new_filename.substr(0, new_filename.length() - 4);
        std::string src_jar = src_dir + "/" + filename;
        std::string dst_jar = src_dir + "/" + new_filename;

        if (move_game_file_exists(dst_jar)) {
            pthread_mutex_unlock(&g_ui_mutex);
            return;
        }

        if (!move_file(src_jar, dst_jar)) {
            log_session_event("GAME_RENAME", "User", "Failed to rename '%s' to '%s'", filename.c_str(), new_filename.c_str());
        } else {
            log_session_event("GAME_RENAME", "User", "Renamed '%s' to '%s'", filename.c_str(), new_filename.c_str());
            std::string src_bmp = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + game_name + ".bmp";
            std::string dst_bmp = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + new_game_name + ".bmp";
            move_file(src_bmp, dst_bmp);

            std::string src_png = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + game_name + ".png";
            std::string dst_png = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + new_game_name + ".png";
            move_file(src_png, dst_png);

            new_game_files[move_target_game_idx] = new_filename;
            new_game_names[move_target_game_idx] = new_game_name;
        }
    } else { // MOVE_ITEM_FOLDER
        std::string target_dir = item.target_path;
        std::string src_jar = src_dir + "/" + filename;
        std::string dst_jar = target_dir + "/" + filename;

        if (!move_file(src_jar, dst_jar)) {
            log_session_event("GAME_MOVE", "User", "Failed to move game '%s' to '%s'", filename.c_str(), target_dir.c_str());
        } else {
            log_session_event("GAME_MOVE", "User", "Moved game '%s' from '%s' to '%s'", filename.c_str(), src_dir.c_str(), target_dir.c_str());

            std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + game_name + ".bmp";
            remove(bmp_path.c_str());
            std::string png_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + game_name + ".png";
            remove(png_path.c_str());
        }

        for (int i = 0; i < (int)c_sessionNames.size(); i++) {
            if (c_sessionNames[i] == game_name) {
                sendCommandToJava(0x0E, i);
                c_sessionNames.erase(c_sessionNames.begin() + i);
                if (i < (int)c_sessionTextures.size()) {
                    if (c_sessionTextures[i]) SDL_DestroyTexture(c_sessionTextures[i]);
                    c_sessionTextures.erase(c_sessionTextures.begin() + i);
                }
                c_sessionCount = (int)c_sessionNames.size();
                if (c_switcherIndex > c_sessionCount) {
                    c_switcherIndex = c_sessionCount;
                }
                break;
            }
        }

        if (move_target_game_idx < (int)new_game_textures.size()) {
            if (new_game_textures[move_target_game_idx]) {
                SDL_DestroyTexture(new_game_textures[move_target_game_idx]);
            }
            new_game_textures.erase(new_game_textures.begin() + move_target_game_idx);
        }
        new_game_files.erase(new_game_files.begin() + move_target_game_idx);
        new_game_names.erase(new_game_names.begin() + move_target_game_idx);
        if (move_target_game_idx < (int)new_game_icon_requested.size()) {
            new_game_icon_requested.erase(new_game_icon_requested.begin() + move_target_game_idx);
        }
        if (move_target_game_idx < (int)new_game_icon_check_time.size()) {
            new_game_icon_check_time.erase(new_game_icon_check_time.begin() + move_target_game_idx);
        }
        if (move_target_game_idx < (int)new_game_icon_request_time.size()) {
            new_game_icon_request_time.erase(new_game_icon_request_time.begin() + move_target_game_idx);
        }

        if (new_game_files.empty()) {
            selected_new_game_idx = 0;
        } else if (selected_new_game_idx >= (int)new_game_files.size()) {
            selected_new_game_idx = (int)new_game_files.size() - 1;
        }
    }
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void draw_move_game_dialog(SDL_Renderer* renderer) {
    if (!move_game_dialog_active) return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 210);
    SDL_RenderFillRect(renderer, NULL);

    SDL_Rect box = { 55, 65, 530, 350 };
    ui_draw_rounded_box(renderer, box, 10, UITheme::CARD_BG);
    ui_draw_rounded_border(renderer, box, 10, UITheme::ACCENT_CYAN);
    SDL_Rect inner_box = { 57, 67, 526, 346 };
    ui_draw_rounded_border(renderer, inner_box, 9, UITheme::CARD_BORDER);

    draw_string(renderer, "CHUYỂN THƯ MỤC / ĐỔI TÊN", 75, 82, 1, UITheme::ACCENT_GOLD);

    std::string name_disp = "Tệp hiện tại: " + move_target_game_name + ".jar";
    if (name_disp.length() > 90) name_disp = name_disp.substr(0, 87) + "...";
    draw_string(renderer, name_disp, 75, 105, 1, UITheme::ACCENT_CYAN);

    SDL_Rect line = { 75, 126, 490, 1 };
    SDL_SetRenderDrawColor(renderer, 50, 70, 100, 255);
    SDL_RenderFillRect(renderer, &line);

    SDL_Rect list_area = { 75, 134, 490, 220 };
    ui_draw_rounded_box(renderer, list_area, 6, SDL_Color{ 14, 18, 28, 255 });
    ui_draw_rounded_border(renderer, list_area, 6, UITheme::CARD_BORDER);

    if (move_dialog_items.empty()) {
        draw_string_centered(renderer, "Không tìm thấy tùy chọn hoặc thư mục!", 320, 235, 1, UITheme::TEXT_MUTED);
    } else {
        int item_height = 38;
        int max_items = 5;
        int scroll_offset = 0;
        if (selected_folder_idx >= max_items) {
            scroll_offset = selected_folder_idx - max_items + 1;
        }

        SDL_RenderSetClipRect(renderer, &list_area);

        for (int i = scroll_offset; i < std::min((int)move_dialog_items.size(), scroll_offset + max_items); i++) {
            int item_y = 140 + (i - scroll_offset) * item_height;
            SDL_Rect item_rect = { 82, item_y, 466, item_height - 4 };

            bool is_sel = (i == selected_folder_idx);
            bool is_rename = (move_dialog_items[i].type == MOVE_ITEM_RENAME);

            if (is_sel) {
                if (is_rename) {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 20, 85, 65, 255 });
                } else {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 30, 75, 130, 255 });
                }
                ui_draw_rounded_border(renderer, item_rect, 6, UITheme::ACCENT_GOLD);
                // Pill indicator
                SDL_Rect pill = { item_rect.x + 3, item_rect.y + 4, 4, item_rect.h - 8 };
                ui_draw_rounded_box(renderer, pill, 2, is_rename ? UITheme::ACCENT_GREEN : UITheme::ACCENT_GOLD);
            } else {
                if (is_rename) {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 18, 36, 32, 255 });
                } else {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 22, 28, 42, 255 });
                }
                ui_draw_rounded_border(renderer, item_rect, 6, SDL_Color{ 40, 52, 75, 255 });
            }

            std::string disp_text = move_dialog_items[i].display_label;
            if (disp_text.length() > 42) disp_text = disp_text.substr(0, 39) + "...";

            SDL_Color text_color = UITheme::TEXT_PRIMARY;
            if (is_sel) {
                text_color = UITheme::ACCENT_GOLD;
            } else if (is_rename) {
                text_color = UITheme::ACCENT_GREEN;
            }

            draw_string(renderer, disp_text, 100, item_y + 10, 1, text_color);
        }

        // Scrollbar indicator for Move/Rename Dialog
        if ((int)move_dialog_items.size() > max_items) {
            ui_draw_scrollbar(renderer, 554, 140, 208, (int)move_dialog_items.size(), max_items, selected_folder_idx);
        }

        SDL_RenderSetClipRect(renderer, NULL);
    }

    ui_draw_keycap_hint(renderer, "Lên/Xuống", "Chọn", 75, 375);
    ui_draw_keycap_hint(renderer, "A", "Thực hiện", 230, 375);
    ui_draw_keycap_hint(renderer, "B", "Hủy", 360, 375);
}

inline void draw_new_game_menu_ui(SDL_Renderer* renderer) {
    SDL_Rect menu_box = { 24, (int)(16 + anim_window_offset_y + 0.5f), 592, 448 };
    std::string count_badge = std::to_string(new_game_files.size()) + " Games";
    ui_draw_window_frame(renderer, menu_box, "TRÌNH DUYỆT GAME JAVA", count_badge);

    SDL_Rect clip_rect = { 40, (int)(56 + anim_window_offset_y + 0.5f), 560, 298 };
    SDL_RenderSetClipRect(renderer, &clip_rect);

    int icon_size = 76;
    int col_spacing = 92;
    int row_spacing = 92;
    int num_cols = 6;
    int grid_start_x = 47;
    int grid_start_y = (int)(66 + anim_window_offset_y + 0.5f);

    int total_grid_rows = ((int)new_game_files.size() + num_cols - 1) / num_cols;
    int start_row = std::max(0, (int)floor(anim_grid_scroll) - 1);
    int end_row = std::min(total_grid_rows, (int)ceil(anim_grid_scroll) + 4);
    int start_idx = start_row * num_cols;
    int end_idx = std::min((int)new_game_files.size(), end_row * num_cols);

    for (int i = start_idx; i < end_idx; i++) {
        int col = i % num_cols;
        int row = i / num_cols;
        
        int x = grid_start_x + col * col_spacing;
        int y = (int)(grid_start_y + (row - anim_grid_scroll) * row_spacing + 0.5f);

        bool is_visible = (y + icon_size >= (int)(45 + anim_window_offset_y) && y <= (int)(360 + anim_window_offset_y));
        if (!is_visible) continue;

        if (i < (int)new_game_textures.size() && new_game_textures[i] == nullptr) {
            std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + new_game_names[i] + ".bmp";
            if (!new_game_icon_requested[i]) {
                SDL_Surface* bmp = SDL_LoadBMP(bmp_path.c_str());
                if (bmp) {
                    if (bmp->w > 0 && bmp->h > 0 && bmp->format != nullptr) {
                        SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
                        new_game_textures[i] = SDL_CreateTextureFromSurface(renderer, bmp);
                    }
                    SDL_FreeSurface(bmp);
                } else {
                    new_game_icon_requested[i] = true;
                    new_game_icon_check_time[i] = SDL_GetTicks();
                    new_game_icon_request_time[i] = SDL_GetTicks();
                    sendCommandToJava(0x0D, i);
                }
            } else {
                Uint32 now = SDL_GetTicks();
                if (now - new_game_icon_request_time[i] <= 5000) {
                    if (now - new_game_icon_check_time[i] >= 200) {
                        new_game_icon_check_time[i] = now;
                        SDL_Surface* bmp = SDL_LoadBMP(bmp_path.c_str());
                        if (bmp) {
                            if (bmp->w > 0 && bmp->h > 0 && bmp->format != nullptr) {
                                SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
                                new_game_textures[i] = SDL_CreateTextureFromSurface(renderer, bmp);
                            }
                            SDL_FreeSurface(bmp);
                        }
                    }
                }
            }
        }

        SDL_Rect card_rect = { x - 2, y - 2, icon_size + 4, icon_size + 4 };
        
        // Active / Background / Paused Session LED Indicator
        int running_sess_idx = -1;
        for (int s = 0; s < (int)c_sessionNames.size(); s++) {
            if (c_sessionNames[s] == new_game_names[i]) {
                running_sess_idx = s;
                break;
            }
        }

        SDL_SetRenderDrawColor(renderer, 18, 24, 36, 255);
        SDL_RenderFillRect(renderer, &card_rect);
        SDL_SetRenderDrawColor(renderer, UITheme::CARD_BORDER.r, UITheme::CARD_BORDER.g, UITheme::CARD_BORDER.b, 255);
        SDL_RenderDrawRect(renderer, &card_rect);

        SDL_Rect dest_rect = { x, y, icon_size, icon_size };
        if (i < (int)new_game_textures.size() && new_game_textures[i] != nullptr) {
            SDL_RenderCopy(renderer, new_game_textures[i], NULL, &dest_rect);
        } else {
            ui_draw_java_placeholder_icon(renderer, dest_rect, new_game_names[i]);
        }

        if (running_sess_idx >= 0) {
            bool is_bg = (running_sess_idx < (int)c_sessionRunInBackground.size() && c_sessionRunInBackground[running_sess_idx] != 0);
            SessionLedStatus led = LED_STATUS_PAUSED;
            if (running_sess_idx == c_sessionIndex) led = LED_STATUS_ACTIVE;
            else if (is_bg) led = LED_STATUS_BACKGROUND;
            ui_draw_session_status_led(renderer, x, y, icon_size, icon_size, led);
        }
    }

    // High-contrast, sharp selection frame for Java Game Grid
    if (new_game_files.size() > 0) {
        int sel_x = (int)(grid_start_x + anim_grid_col * col_spacing + 0.5f);
        int sel_y = (int)(grid_start_y + (anim_grid_row - anim_grid_scroll) * row_spacing + 0.5f);
        ui_draw_grid_selection_frame(renderer, sel_x, sel_y, icon_size);
    }

    // Vertical Scrollbar for Java Game Grid
    if (total_grid_rows > 3) {
        ui_draw_scrollbar(renderer, 594, (int)(62 + anim_window_offset_y + 0.5f), 286, total_grid_rows, 3, anim_grid_scroll);
    }

    SDL_RenderSetClipRect(renderer, NULL);

    // Selected Game Info Bar
    SDL_Rect info_bar = { 44, (int)(362 + anim_window_offset_y + 0.5f), 552, 40 };
    ui_draw_rounded_box(renderer, info_bar, 8, SDL_Color{ 14, 19, 30, 255 });
    ui_draw_rounded_border(renderer, info_bar, 8, UITheme::CARD_BORDER);

    if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_names.size()) {
        static int cached_sel_idx = -1;
        static std::string cached_disp_name = "";
        static std::string cached_idx_str = "";
        static int cached_idx_x = 0;

        if (selected_new_game_idx != cached_sel_idx || cached_disp_name.empty()) {
            cached_sel_idx = selected_new_game_idx;
            cached_idx_str = "[" + std::to_string(selected_new_game_idx + 1) + "/" + std::to_string(new_game_names.size()) + "]";
            int idx_w = get_string_width(renderer, cached_idx_str, 1);
            cached_idx_x = 44 + 552 - idx_w - 16;

            std::string sel_game_name = new_game_names[selected_new_game_idx];
            int max_name_w = cached_idx_x - 56 - 16;
            while (sel_game_name.length() > 3 && get_string_width(renderer, sel_game_name + "...", 1) > max_name_w) {
                utf8_pop_back(sel_game_name);
            }
            if (sel_game_name != new_game_names[selected_new_game_idx]) {
                sel_game_name += "...";
            }
            cached_disp_name = sel_game_name;
        }

        draw_string(renderer, cached_disp_name, 56, (int)(374 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_GOLD);
        draw_string(renderer, cached_idx_str, cached_idx_x, (int)(374 + anim_window_offset_y + 0.5f), 1, UITheme::TEXT_MUTED);
    }

    // Modern Keycap Footer
    int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
    ui_draw_keycap_hint(renderer, "A", "Chơi", 55, footer_y, UITheme::ACCENT_GREEN);
    ui_draw_keycap_hint(renderer, "X", "Xóa", 160, footer_y, UITheme::ACCENT_RED);
    ui_draw_keycap_hint(renderer, "Y", "Di chuyển/Đổi tên", 270, footer_y, UITheme::ACCENT_GOLD);
    ui_draw_keycap_hint(renderer, "B", "Thoát", 490, footer_y);

    draw_move_game_dialog(renderer);
}
