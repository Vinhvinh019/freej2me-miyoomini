#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <algorithm>
#include <dirent.h>
#include <cmath>
#include "ui_renderer.h"
#include "ipc_protocol.h"
#include "crash_logger.h"
#include "cheat_engine.h"
#include "rms_cheat_engine.h"

extern SDL_Renderer* mRenderer;
extern SDL_Texture* mTexture;
extern int source_width;
extern int source_height;
extern int KEY_STAR;
extern float anim_window_offset_y;
extern pthread_mutex_t g_ui_mutex;
extern bool capturing;
extern int rotate;
extern void scan_new_games(SDL_Renderer* renderer);
extern void free_new_game_textures();
extern bool new_game_menu_active;
extern bool move_game_dialog_active;
extern int selected_new_game_idx;
extern std::vector<std::string> new_game_names;
extern bool vk_active;

enum MenuLevel {
    MENU_LEVEL_MAIN = 0,
    MENU_LEVEL_SETTINGS,
    MENU_LEVEL_RMS,
    MENU_LEVEL_RMS_LIST,
    MENU_LEVEL_CHEAT,
    MENU_LEVEL_RMS_CHEAT
};

static MenuLevel c_menuLevel = MENU_LEVEL_MAIN;
static int c_submenuSettingsIndex = 0;  // 0..5: Hiển thị, 6..10: Điều khiển
static int c_submenuRmsIndex = 0;       // 0: Tạo file lưu, 1: Đọc file lưu, 2: Xóa dữ liệu, 3: Cheat RMS
static int selected_rms_file_idx = 0;
static std::vector<std::string> c_rmsFilesList;

inline float get_settings_raw_y(int index) {
    if (index < 6) {
        return 30.0f + (float)index * 38.0f;
    } else {
        return 292.0f + (float)(index - 6) * 38.0f;
    }
}

static bool menu_active = false;
static Uint32 last_menu_input_time = 0;
static int c_menuSelectedIndex = 0;
static int c_rotation = 0;
static float c_speedMultiplier = 1.2f;
static int c_scaleQuality = 1;
static bool c_gpu2d = true;
static bool c_frameThrottle = false;
static bool c_showKey = false;
static int c_showFpsPosition = 0;
static bool c_runInBackground = false;
static int c_dpadMode = 0;   // 0: Phím điều hướng, 1: Phím số 2 4 6 8
static int c_okKeyMode = 0;  // 0: Phím giữa, 1: Phím số 5
static bool c_swap0And2 = false; // Hoán đổi 0 và 2 (up) - mặc định tắt
int c_sessionIndex = 0;
int c_sessionCount = 1;
std::vector<std::string> c_sessionNames;
static std::vector<float> c_sessionSpeeds;
static std::vector<std::string> c_sessionResolutions;
static std::vector<std::vector<int>> c_sessionPresetRotations;
static std::vector<std::vector<int>> c_sessionPresetScaleQualities;
static std::vector<int> c_sessionDpadModes;
static std::vector<int> c_sessionOkKeyModes;
std::vector<int> c_sessionRunInBackground;
static std::vector<int> c_sessionFrameThrottle;
static std::vector<int> c_sessionSwap0And2;
std::vector<SDL_Texture*> c_sessionTextures;

struct ResolutionPreset {
    int w;
    int h;
    const char* label;
};

static const ResolutionPreset RESOLUTION_PRESETS[] = {
    { 128, 128, "128x128" },
    { 128, 160, "128x160" },
    { 240, 320, "240x320" },
    { 320, 240, "320x240" },
    { 360, 640, "360x640" },
    { 640, 480, "640x480" }
};
static const int NUM_RESOLUTION_PRESETS = sizeof(RESOLUTION_PRESETS) / sizeof(RESOLUTION_PRESETS[0]);

static int c_resolutionIndex = 2; // Default 240x320
int c_switcherIndex = 0;
std::string c_rootPath = "";

static float anim_menu_y = 156.0f;
static float anim_menu_alpha = 0.0f;
static float anim_main_menu_scroll = 0.0f;
static float anim_settings_scroll = 0.0f;
static float anim_rms_y = 100.0f;
static float anim_rms_list_scroll = 0.0f;
static float anim_switcher_x = 0.0f;

enum ConfirmType {
    CONFIRM_NONE = 0,
    CONFIRM_CLOSE_GAME,
    CONFIRM_DELETE_GAME,
    CONFIRM_EXIT_APP,
    CONFIRM_CLEAR_RMS,
    CONFIRM_DELETE_RMS_FILE
};

static ConfirmType confirm_dialog_type = CONFIRM_NONE;
static int confirm_target_idx = -1;
static std::string confirm_target_name = "";
static int confirm_selected_option = 1;

static int orig_rotation = 0;
static float orig_speedMultiplier = 1.2f;
static int orig_resolutionIndex = 2;
static int orig_scaleQuality = 1;
static bool orig_gpu2d = true;
static bool orig_frameThrottle = false;
static bool orig_showKey = false;
static int orig_showFpsPosition = 0;
static bool orig_runInBackground = false;
static int orig_dpadMode = 0;
static int orig_okKeyMode = 0;
static bool orig_swap0And2 = false;
static int orig_sessionIndex = 0;
static std::vector<std::vector<int>> orig_sessionPresetRotations;
static std::vector<std::vector<int>> orig_sessionPresetScaleQualities;
static std::vector<float> orig_sessionSpeeds;
static std::vector<std::string> orig_sessionResolutions;
static std::vector<int> orig_sessionDpadModes;
static std::vector<int> orig_sessionOkKeyModes;
static std::vector<int> orig_sessionRunInBackground;
static std::vector<int> orig_sessionFrameThrottle;
static std::vector<int> orig_sessionSwap0And2;

static const float SPEED_STEPS[] = {
    0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f, 2.0f,
    2.5f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f
};
static const int NUM_SPEED_STEPS = sizeof(SPEED_STEPS) / sizeof(SPEED_STEPS[0]);

inline int get_closest_speed_step_index(float speed) {
    int closest_idx = 0;
    float min_diff = fabs(speed - SPEED_STEPS[0]);
    for (int i = 1; i < NUM_SPEED_STEPS; i++) {
        float diff = fabs(speed - SPEED_STEPS[i]);
        if (diff < min_diff) {
            min_diff = diff;
            closest_idx = i;
        }
    }
    return closest_idx;
}

inline void read_freej2me_state() {
    std::ifstream file("freej2me_state.txt");
    if (file.is_open()) {
        std::string line1, line2, line3, line4, line5, line6, line7, line8, line9, line10, line11, line12, line13, line14;
        if (std::getline(file, line1)) {
            c_sessionIndex = atoi(line1.c_str());
        }
        if (std::getline(file, line2)) {
            c_sessionCount = atoi(line2.c_str());
            if (c_sessionCount < 0) c_sessionCount = 0;
        }
        if (std::getline(file, line3)) {
            c_sessionNames.clear();
            std::stringstream ss(line3);
            std::string name;
            while (std::getline(ss, name, '|')) {
                if (!name.empty()) {
                    c_sessionNames.push_back(name);
                }
            }
            c_sessionCount = (int)c_sessionNames.size();
            if (c_sessionCount == 0) {
                c_sessionIndex = -1;
            } else if (c_sessionIndex < 0 || c_sessionIndex >= c_sessionCount) {
                c_sessionIndex = 0;
            }
        }
        if (std::getline(file, line4)) {
            if (!line4.empty()) {
                c_rootPath = line4;
            }
        }
        if (std::getline(file, line5)) {
            c_sessionSpeeds.clear();
            std::stringstream ss(line5);
            std::string sp_item;
            while (std::getline(ss, sp_item, '|')) {
                float sp = atof(sp_item.c_str());
                if (sp <= 0.0f) sp = 1.2f;
                c_sessionSpeeds.push_back(sp);
            }
            if (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionSpeeds.size()) {
                c_speedMultiplier = c_sessionSpeeds[c_sessionIndex];
            } else if (!c_sessionSpeeds.empty()) {
                c_speedMultiplier = c_sessionSpeeds[0];
            }
        }
        if (std::getline(file, line6)) {
            c_sessionResolutions.clear();
            std::stringstream ss(line6);
            std::string res_item;
            while (std::getline(ss, res_item, '|')) {
                c_sessionResolutions.push_back(res_item);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionResolutions.size()) ? c_sessionIndex : 0;
            if (!c_sessionResolutions.empty()) {
                std::string currentRes = c_sessionResolutions[targetIdx];
                for (int r = 0; r < NUM_RESOLUTION_PRESETS; r++) {
                    if (currentRes == RESOLUTION_PRESETS[r].label) {
                        c_resolutionIndex = r;
                        break;
                    }
                }
            }
        }
        if (std::getline(file, line7)) {
            c_sessionPresetRotations.clear();
            std::stringstream ss(line7);
            std::string sess_rot_item;
            while (std::getline(ss, sess_rot_item, '|')) {
                std::vector<int> preset_rots;
                std::stringstream ss2(sess_rot_item);
                std::string rot_val;
                while (std::getline(ss2, rot_val, ',')) {
                    preset_rots.push_back(atoi(rot_val.c_str()));
                }
                while (preset_rots.size() < NUM_RESOLUTION_PRESETS) {
                    preset_rots.push_back(0);
                }
                c_sessionPresetRotations.push_back(preset_rots);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionPresetRotations.size()) ? c_sessionIndex : 0;
            if (!c_sessionPresetRotations.empty() && targetIdx < (int)c_sessionPresetRotations.size()) {
                if (c_resolutionIndex >= 0 && c_resolutionIndex < (int)c_sessionPresetRotations[targetIdx].size()) {
                    c_rotation = c_sessionPresetRotations[targetIdx][c_resolutionIndex];
                }
            }
        }
        if (std::getline(file, line8)) {
            c_sessionPresetScaleQualities.clear();
            std::stringstream ss(line8);
            std::string sess_sq_item;
            while (std::getline(ss, sess_sq_item, '|')) {
                std::vector<int> preset_sqs;
                std::stringstream ss2(sess_sq_item);
                std::string sq_val;
                while (std::getline(ss2, sq_val, ',')) {
                    preset_sqs.push_back(atoi(sq_val.c_str()));
                }
                while (preset_sqs.size() < NUM_RESOLUTION_PRESETS) {
                    preset_sqs.push_back(1);
                }
                c_sessionPresetScaleQualities.push_back(preset_sqs);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionPresetScaleQualities.size()) ? c_sessionIndex : 0;
            if (!c_sessionPresetScaleQualities.empty() && targetIdx < (int)c_sessionPresetScaleQualities.size()) {
                if (c_resolutionIndex >= 0 && c_resolutionIndex < (int)c_sessionPresetScaleQualities[targetIdx].size()) {
                    c_scaleQuality = c_sessionPresetScaleQualities[targetIdx][c_resolutionIndex];
                    if (c_scaleQuality < 0 || c_scaleQuality >= 4) c_scaleQuality = 1;
                }
            }
        }
        if (std::getline(file, line9)) {
            c_sessionDpadModes.clear();
            std::stringstream ss(line9);
            std::string dpad_val;
            while (std::getline(ss, dpad_val, '|')) {
                c_sessionDpadModes.push_back(atoi(dpad_val.c_str()));
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionDpadModes.size()) ? c_sessionIndex : 0;
            if (!c_sessionDpadModes.empty() && targetIdx < (int)c_sessionDpadModes.size()) {
                c_dpadMode = c_sessionDpadModes[targetIdx];
            }
        }
        if (std::getline(file, line10)) {
            c_sessionOkKeyModes.clear();
            std::stringstream ss(line10);
            std::string ok_val;
            while (std::getline(ss, ok_val, '|')) {
                c_sessionOkKeyModes.push_back(atoi(ok_val.c_str()));
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionOkKeyModes.size()) ? c_sessionIndex : 0;
            if (!c_sessionOkKeyModes.empty() && targetIdx < (int)c_sessionOkKeyModes.size()) {
                c_okKeyMode = c_sessionOkKeyModes[targetIdx];
            }
        }
        if (std::getline(file, line11)) {
            c_sessionRunInBackground.clear();
            std::stringstream ss(line11);
            std::string bg_val;
            while (std::getline(ss, bg_val, '|')) {
                c_sessionRunInBackground.push_back(atoi(bg_val.c_str()) != 0 ? 1 : 0);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionRunInBackground.size()) ? c_sessionIndex : 0;
            if (!c_sessionRunInBackground.empty() && targetIdx < (int)c_sessionRunInBackground.size()) {
                c_runInBackground = (c_sessionRunInBackground[targetIdx] != 0);
            }
        }
        if (std::getline(file, line12)) {
            c_sessionFrameThrottle.clear();
            std::stringstream ss(line12);
            std::string thr_val;
            while (std::getline(ss, thr_val, '|')) {
                c_sessionFrameThrottle.push_back(atoi(thr_val.c_str()) != 0 ? 1 : 0);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionFrameThrottle.size()) ? c_sessionIndex : 0;
            if (!c_sessionFrameThrottle.empty() && targetIdx < (int)c_sessionFrameThrottle.size()) {
                c_frameThrottle = (c_sessionFrameThrottle[targetIdx] != 0);
            }
        }
        if (std::getline(file, line13)) {
            c_sessionSwap0And2.clear();
            std::stringstream ss(line13);
            std::string sw_val;
            while (std::getline(ss, sw_val, '|')) {
                c_sessionSwap0And2.push_back(atoi(sw_val.c_str()) != 0 ? 1 : 0);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionSwap0And2.size()) ? c_sessionIndex : 0;
            if (!c_sessionSwap0And2.empty() && targetIdx < (int)c_sessionSwap0And2.size()) {
                c_swap0And2 = (c_sessionSwap0And2[targetIdx] != 0);
            }
        }
        if (std::getline(file, line14)) {
            int pos = atoi(line14.c_str());
            if (pos < 0 || pos > 4) pos = 0;
            c_showFpsPosition = pos;
        }
        file.close();

        while (c_sessionSpeeds.size() < (size_t)c_sessionCount) c_sessionSpeeds.push_back(1.0f);
        while (c_sessionResolutions.size() < (size_t)c_sessionCount) c_sessionResolutions.push_back("320x240");
        while (c_sessionPresetRotations.size() < (size_t)c_sessionCount) c_sessionPresetRotations.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 0));
        while (c_sessionPresetScaleQualities.size() < (size_t)c_sessionCount) c_sessionPresetScaleQualities.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 1));
        while (c_sessionDpadModes.size() < (size_t)c_sessionCount) c_sessionDpadModes.push_back(0);
        while (c_sessionOkKeyModes.size() < (size_t)c_sessionCount) c_sessionOkKeyModes.push_back(0);
        while (c_sessionRunInBackground.size() < (size_t)c_sessionCount) c_sessionRunInBackground.push_back(0);
        while (c_sessionFrameThrottle.size() < (size_t)c_sessionCount) c_sessionFrameThrottle.push_back(0);
        while (c_sessionSwap0And2.size() < (size_t)c_sessionCount) c_sessionSwap0And2.push_back(0);
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
}

inline void write_freej2me_state() {
    FILE* fp = fopen("freej2me_state.txt", "w");
    if (fp) {
        fprintf(fp, "%d\n", c_sessionIndex);
        fprintf(fp, "%d\n", c_sessionCount);
        for (size_t i = 0; i < c_sessionNames.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%s", c_sessionNames[i].c_str());
        }
        fprintf(fp, "\n%s\n", c_rootPath.c_str());
        for (size_t i = 0; i < c_sessionSpeeds.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%.1f", c_sessionSpeeds[i]);
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionResolutions.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%s", c_sessionResolutions[i].c_str());
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionPresetRotations.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            for (size_t r = 0; r < c_sessionPresetRotations[i].size(); r++) {
                if (r > 0) fprintf(fp, ",");
                fprintf(fp, "%d", c_sessionPresetRotations[i][r]);
            }
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionPresetScaleQualities.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            for (size_t r = 0; r < c_sessionPresetScaleQualities[i].size(); r++) {
                if (r > 0) fprintf(fp, ",");
                fprintf(fp, "%d", c_sessionPresetScaleQualities[i][r]);
            }
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionDpadModes.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionDpadModes[i]);
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionOkKeyModes.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionOkKeyModes[i]);
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionRunInBackground.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionRunInBackground[i]);
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionFrameThrottle.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionFrameThrottle[i]);
        }
        fprintf(fp, "\n");
        for (size_t i = 0; i < c_sessionSwap0And2.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionSwap0And2[i]);
        }
        fprintf(fp, "\n");
        fprintf(fp, "%d\n", c_showFpsPosition);
        fclose(fp);
    }
}

inline void load_session_icons(SDL_Renderer* renderer) {
    pthread_mutex_lock(&g_ui_mutex);
    for (auto tex : c_sessionTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    c_sessionTextures.clear();
    
    for (int i = 0; i < (int)c_sessionNames.size(); i++) {
        std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + c_sessionNames[i] + ".bmp";
        SDL_Surface* bmp = SDL_LoadBMP(bmp_path.c_str());
        if (bmp) {
            if (bmp->w > 0 && bmp->h > 0 && bmp->format != nullptr) {
                SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
                SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, bmp);
                c_sessionTextures.push_back(tex);
            } else {
                c_sessionTextures.push_back(nullptr);
            }
            SDL_FreeSurface(bmp);
        } else {
            c_sessionTextures.push_back(nullptr);
        }
    }
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void free_session_icons() {
    pthread_mutex_lock(&g_ui_mutex);
    for (auto tex : c_sessionTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    c_sessionTextures.clear();
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void open_menu() {
    pthread_mutex_lock(&g_ui_mutex);
    int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
    sendKey(select_key, false);

    read_freej2me_state();
    load_session_icons(mRenderer);

    orig_rotation = c_rotation;
    orig_speedMultiplier = c_speedMultiplier;
    orig_resolutionIndex = c_resolutionIndex;
    orig_scaleQuality = c_scaleQuality;
    orig_gpu2d = c_gpu2d;
    orig_frameThrottle = c_frameThrottle;
    orig_showKey = c_showKey;
    orig_showFpsPosition = c_showFpsPosition;
    orig_runInBackground = c_runInBackground;
    orig_dpadMode = c_dpadMode;
    orig_okKeyMode = c_okKeyMode;
    orig_swap0And2 = c_swap0And2;
    orig_sessionIndex = c_sessionIndex;
    orig_sessionPresetRotations = c_sessionPresetRotations;
    orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
    orig_sessionSpeeds = c_sessionSpeeds;
    orig_sessionResolutions = c_sessionResolutions;
    orig_sessionDpadModes = c_sessionDpadModes;
    orig_sessionOkKeyModes = c_sessionOkKeyModes;
    orig_sessionRunInBackground = c_sessionRunInBackground;
    orig_sessionFrameThrottle = c_sessionFrameThrottle;
    orig_sessionSwap0And2 = c_sessionSwap0And2;

    if (c_sessionCount > 0 && c_sessionIndex >= 0) {
        c_switcherIndex = c_sessionIndex + 1;
    } else {
        c_switcherIndex = 0;
        c_sessionIndex = -1;
    }
    c_menuSelectedIndex = 0;
    c_menuLevel = MENU_LEVEL_MAIN;
    c_submenuSettingsIndex = 0;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    menu_active = true;

    anim_switcher_x = (float)c_switcherIndex;
    anim_menu_y = 156.0f;
    anim_menu_alpha = 0.0f;
    anim_main_menu_scroll = 0.0f;
    anim_settings_scroll = 0.0f;
    anim_window_offset_y = -10.0f;

    sendCommandToJava(0x01, 0);
    log_session_event("MENU_OPEN", "User", "System menu opened");
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void apply_and_close_menu() {
    pthread_mutex_lock(&g_ui_mutex);
    int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
    sendKey(select_key, false);

    menu_active = false;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    c_menuLevel = MENU_LEVEL_MAIN;
    vk_active = false;
    FILE* fk = fopen("/tmp/freej2me_kb", "w");
    if (fk) {
        fprintf(fk, "0");
        fclose(fk);
    }
    free_session_icons();
    free_new_game_textures();
    
    if (c_switcherIndex > 0) {
        c_sessionIndex = c_switcherIndex - 1;
    }
    int targetSess = c_sessionIndex;

    for (size_t s = 0; s < orig_sessionPresetRotations.size() && s < c_sessionPresetRotations.size(); s++) {
        c_sessionPresetRotations[s] = orig_sessionPresetRotations[s];
    }
    for (size_t s = 0; s < orig_sessionPresetScaleQualities.size() && s < c_sessionPresetScaleQualities.size(); s++) {
        c_sessionPresetScaleQualities[s] = orig_sessionPresetScaleQualities[s];
    }
    for (size_t s = 0; s < orig_sessionSpeeds.size() && s < c_sessionSpeeds.size(); s++) {
        c_sessionSpeeds[s] = orig_sessionSpeeds[s];
    }
    for (size_t s = 0; s < orig_sessionResolutions.size() && s < c_sessionResolutions.size(); s++) {
        c_sessionResolutions[s] = orig_sessionResolutions[s];
    }
    for (size_t s = 0; s < orig_sessionDpadModes.size() && s < c_sessionDpadModes.size(); s++) {
        c_sessionDpadModes[s] = orig_sessionDpadModes[s];
    }
    for (size_t s = 0; s < orig_sessionOkKeyModes.size() && s < c_sessionOkKeyModes.size(); s++) {
        c_sessionOkKeyModes[s] = orig_sessionOkKeyModes[s];
    }
    for (size_t s = 0; s < orig_sessionSwap0And2.size() && s < c_sessionSwap0And2.size(); s++) {
        c_sessionSwap0And2[s] = orig_sessionSwap0And2[s];
    }

    for (size_t s = 0; s < c_sessionPresetRotations.size(); s++) {
        if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
            c_sessionPresetRotations[s][c_resolutionIndex] = c_rotation;
        }
    }
    for (size_t s = 0; s < c_sessionPresetScaleQualities.size(); s++) {
        if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
            c_sessionPresetScaleQualities[s][c_resolutionIndex] = c_scaleQuality;
        }
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionResolutions.size()) {
        c_sessionResolutions[targetSess] = RESOLUTION_PRESETS[c_resolutionIndex].label;
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionSpeeds.size()) {
        c_sessionSpeeds[targetSess] = c_speedMultiplier;
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionDpadModes.size()) {
        c_sessionDpadModes[targetSess] = c_dpadMode;
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionOkKeyModes.size()) {
        c_sessionOkKeyModes[targetSess] = c_okKeyMode;
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionSwap0And2.size()) {
        c_sessionSwap0And2[targetSess] = c_swap0And2 ? 1 : 0;
    }

    if (c_sessionIndex != orig_sessionIndex) {
        sendCommandToJava(0x08, c_sessionIndex);
    }
    if (c_resolutionIndex != orig_resolutionIndex) {
        sendCommandToJava(0x10, c_resolutionIndex);
    }
    if (c_rotation != orig_rotation || c_resolutionIndex != orig_resolutionIndex) {
        rotate = c_rotation;
        sendCommandToJava(0x03, c_rotation);
    }
    if (c_speedMultiplier != orig_speedMultiplier) {
        orig_speedMultiplier = c_speedMultiplier;
        int speedVal = (int)(c_speedMultiplier * 10.0f + 0.5f);
        sendCommandToJava(0x04, speedVal);
    }
    if (c_scaleQuality != orig_scaleQuality || c_resolutionIndex != orig_resolutionIndex) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
        if (mTexture && source_width > 0 && source_height > 0) {
            SDL_DestroyTexture(mTexture);
            mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
        }
        sendCommandToJava(0x09, c_scaleQuality);
    }
    if (c_showFpsPosition != orig_showFpsPosition) {
        orig_showFpsPosition = c_showFpsPosition;
        sendCommandToJava(0x06, c_showFpsPosition);
    }
    if (c_gpu2d != orig_gpu2d) {
        orig_gpu2d = c_gpu2d;
        sendCommandToJava(0x25, c_gpu2d ? 1 : 0);
    }
    if (c_frameThrottle != orig_frameThrottle) {
        orig_frameThrottle = c_frameThrottle;
        sendCommandToJava(0x26, c_frameThrottle ? 1 : 0);
    }
    orig_sessionFrameThrottle = c_sessionFrameThrottle;
    for (size_t s = 0; s < c_sessionRunInBackground.size(); s++) {
        int orig_bg = (s < orig_sessionRunInBackground.size()) ? orig_sessionRunInBackground[s] : 0;
        if (c_sessionRunInBackground[s] != orig_bg) {
            sendCommandToJava(0x07, (((int)s + 1) << 8) | (c_sessionRunInBackground[s] ? 1 : 0));
        }
    }
    orig_sessionRunInBackground = c_sessionRunInBackground;
    orig_runInBackground = c_runInBackground;
    if (c_dpadMode != orig_dpadMode) {
        orig_dpadMode = c_dpadMode;
        sendCommandToJava(0x11, c_dpadMode);
    }
    if (c_okKeyMode != orig_okKeyMode) {
        orig_okKeyMode = c_okKeyMode;
        sendCommandToJava(0x12, c_okKeyMode);
    }
    if (c_swap0And2 != orig_swap0And2) {
        orig_swap0And2 = c_swap0And2;
        sendCommandToJava(0x27, c_swap0And2 ? 1 : 0);
    }
    orig_sessionSwap0And2 = c_sessionSwap0And2;

    sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
    write_freej2me_state();

    log_session_event("MENU_APPLY", "User", "Menu applied: sess=%d/%d, res=%s, rot=%d, spd=%.1f, dpad=%d, ok=%d",
                      c_sessionIndex, c_sessionCount, RESOLUTION_PRESETS[c_resolutionIndex].label, c_rotation, c_speedMultiplier, c_dpadMode, c_okKeyMode);
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void cancel_and_close_menu() {
    pthread_mutex_lock(&g_ui_mutex);
    if (c_sessionCount == 0) {
        pthread_mutex_unlock(&g_ui_mutex);
        log_session_event("SYS_EXIT", "User", "Cancelled menu with 0 sessions, exiting emulator.");
        capturing = false;
        sendQuitEvent();
        exit(0);
        return;
    }

    int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
    sendKey(select_key, false);

    menu_active = false;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    c_menuLevel = MENU_LEVEL_MAIN;
    free_session_icons();
    free_new_game_textures();

    c_sessionPresetRotations = orig_sessionPresetRotations;
    c_sessionPresetScaleQualities = orig_sessionPresetScaleQualities;
    c_sessionSpeeds = orig_sessionSpeeds;
    c_sessionResolutions = orig_sessionResolutions;
    c_sessionDpadModes = orig_sessionDpadModes;
    c_sessionOkKeyModes = orig_sessionOkKeyModes;
    c_sessionRunInBackground = orig_sessionRunInBackground;
    c_sessionFrameThrottle = orig_sessionFrameThrottle;
    c_sessionSwap0And2 = orig_sessionSwap0And2;

    c_speedMultiplier = orig_speedMultiplier;
    c_runInBackground = orig_runInBackground;
    c_resolutionIndex = orig_resolutionIndex;
    c_rotation = orig_rotation;
    c_scaleQuality = orig_scaleQuality;
    c_gpu2d = orig_gpu2d;
    c_frameThrottle = orig_frameThrottle;
    c_showFpsPosition = orig_showFpsPosition;
    c_dpadMode = orig_dpadMode;
    c_okKeyMode = orig_okKeyMode;
    c_swap0And2 = orig_swap0And2;
    c_sessionIndex = orig_sessionIndex;

    sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
    log_session_event("MENU_CANCEL", "User", "Menu cancelled and closed");
    pthread_mutex_unlock(&g_ui_mutex);
}

inline void scan_rms_backup_files() {
    c_rmsFilesList.clear();
    selected_rms_file_idx = 0;
    anim_rms_list_scroll = 0.0f;

    std::string root = c_rootPath;
    if (root.empty()) root = "/mnt/mmc/ROMS/J2ME";
    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) root.pop_back();

    std::string game_name = "";
    int target_sess = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
    if (target_sess >= 0 && target_sess < (int)c_sessionNames.size()) {
        game_name = c_sessionNames[target_sess];
    } else if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_names.size()) {
        game_name = new_game_names[selected_new_game_idx];
    }

    if (game_name.empty()) return;

    std::string rms_dir = root + "/.rms/" + game_name;
    DIR* dir = opendir(rms_dir.c_str());
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            if (entry->d_name[0] == '.') continue;
            std::string fname(entry->d_name);
            c_rmsFilesList.push_back(fname);
        }
        closedir(dir);
        std::sort(c_rmsFilesList.begin(), c_rmsFilesList.end(), std::greater<std::string>());
    }
}

inline void handle_menu_change(bool right) {
    int dir = right ? 1 : -1;
    if (c_menuLevel == MENU_LEVEL_MAIN) {
        switch (c_menuSelectedIndex) {
            case 0:
                c_switcherIndex = (c_switcherIndex + dir + c_sessionCount + 1) % (c_sessionCount + 1);
                if (c_switcherIndex > 0) {
                    int targetIdx = c_switcherIndex - 1;
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionSpeeds.size()) {
                        c_speedMultiplier = c_sessionSpeeds[targetIdx];
                        orig_speedMultiplier = c_speedMultiplier;
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionResolutions.size()) {
                        std::string res = c_sessionResolutions[targetIdx];
                        for (int r = 0; r < NUM_RESOLUTION_PRESETS; r++) {
                            if (res == RESOLUTION_PRESETS[r].label) {
                                c_resolutionIndex = r;
                                orig_resolutionIndex = r;
                                break;
                            }
                        }
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionPresetRotations.size()) {
                        if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                            c_rotation = c_sessionPresetRotations[targetIdx][c_resolutionIndex];
                            orig_rotation = c_rotation;
                        }
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionPresetScaleQualities.size()) {
                        if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                            c_scaleQuality = c_sessionPresetScaleQualities[targetIdx][c_resolutionIndex];
                            orig_scaleQuality = c_scaleQuality;
                        }
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionDpadModes.size()) {
                        c_dpadMode = c_sessionDpadModes[targetIdx];
                        orig_dpadMode = c_dpadMode;
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionOkKeyModes.size()) {
                        c_okKeyMode = c_sessionOkKeyModes[targetIdx];
                        orig_okKeyMode = c_okKeyMode;
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionRunInBackground.size()) {
                        c_runInBackground = (c_sessionRunInBackground[targetIdx] != 0);
                    } else {
                        c_runInBackground = false;
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionFrameThrottle.size()) {
                        c_frameThrottle = (c_sessionFrameThrottle[targetIdx] != 0);
                        orig_frameThrottle = c_frameThrottle;
                    } else {
                        c_frameThrottle = false;
                        orig_frameThrottle = false;
                    }
                    if (targetIdx >= 0 && targetIdx < (int)c_sessionSwap0And2.size()) {
                        c_swap0And2 = (c_sessionSwap0And2[targetIdx] != 0);
                        orig_swap0And2 = c_swap0And2;
                    } else {
                        c_swap0And2 = false;
                        orig_swap0And2 = false;
                    }
                }
                break;
            case 1: { // Tốc độ game
                int idx = get_closest_speed_step_index(c_speedMultiplier);
                idx += dir;
                if (idx < 0) idx = 0;
                if (idx >= NUM_SPEED_STEPS) idx = NUM_SPEED_STEPS - 1;
                c_speedMultiplier = SPEED_STEPS[idx];
                int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
                if (currentTarget >= 0 && currentTarget < (int)c_sessionSpeeds.size()) {
                    c_sessionSpeeds[currentTarget] = c_speedMultiplier;
                }
                break;
            }
            case 2: { // Chạy ẩn dưới nền (theo từng game)
                c_runInBackground = !c_runInBackground;
                int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
                if (currentTarget >= 0) {
                    if (currentTarget >= (int)c_sessionRunInBackground.size()) {
                        c_sessionRunInBackground.resize(currentTarget + 1, 0);
                    }
                    c_sessionRunInBackground[currentTarget] = c_runInBackground ? 1 : 0;
                }
                break;
            }
            case 3: // Cài đặt ➔
                if (right) {
                    c_menuLevel = MENU_LEVEL_SETTINGS;
                    c_submenuSettingsIndex = 0;
                    anim_settings_scroll = 0.0f;
                    anim_window_offset_y = -8.0f;
                }
                break;
            case 4: // Lưu/Tải dữ liệu ➔
                if (right) {
                    c_menuLevel = MENU_LEVEL_RMS;
                    c_submenuRmsIndex = 0;
                    anim_rms_y = 100.0f;
                    anim_window_offset_y = -8.0f;
                }
                break;
            case 5: // Công cụ Cheat ➔
                if (right) {
                    load_cheat_fields();
                    c_menuLevel = MENU_LEVEL_CHEAT;
                    anim_window_offset_y = -8.0f;
                }
                break;
        }
    } else if (c_menuLevel == MENU_LEVEL_SETTINGS) {
        int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
        switch (c_submenuSettingsIndex) {
            case 0: { // Độ phân giải
                c_resolutionIndex = (c_resolutionIndex + dir + NUM_RESOLUTION_PRESETS) % NUM_RESOLUTION_PRESETS;
                if (currentTarget >= 0 && currentTarget < (int)c_sessionResolutions.size()) {
                    c_sessionResolutions[currentTarget] = RESOLUTION_PRESETS[c_resolutionIndex].label;
                }
                if (currentTarget >= 0 && currentTarget < (int)c_sessionPresetRotations.size()) {
                    if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                        c_rotation = c_sessionPresetRotations[currentTarget][c_resolutionIndex];
                    }
                }
                if (currentTarget >= 0 && currentTarget < (int)c_sessionPresetScaleQualities.size()) {
                    if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                        c_scaleQuality = c_sessionPresetScaleQualities[currentTarget][c_resolutionIndex];
                    }
                }
                break;
            }
            case 1: { // Xoay màn hình
                c_rotation = (c_rotation + dir + 4) % 4;
                for (size_t s = 0; s < c_sessionPresetRotations.size(); s++) {
                    if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                        c_sessionPresetRotations[s][c_resolutionIndex] = c_rotation;
                    }
                }
                break;
            }
            case 2: { // Bộ lọc hình ảnh (GLES 3.2: 0=Gốc, 1=Cân bằng nét (Pixellate), 2=Mềm (Linear), 3=Mượt 2D (xBR))
                c_scaleQuality = (c_scaleQuality + dir + 4) % 4;
                for (size_t s = 0; s < c_sessionPresetScaleQualities.size(); s++) {
                    if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                        c_sessionPresetScaleQualities[s][c_resolutionIndex] = c_scaleQuality;
                    }
                }
                break;
            }
            case 3: { // Tăng tốc 2D (GPU)
                c_gpu2d = !c_gpu2d;
                break;
            }
            case 4: { // Hãm tốc (24 FPS) - theo từng game
                c_frameThrottle = !c_frameThrottle;
                if (currentTarget >= 0) {
                    if (currentTarget >= (int)c_sessionFrameThrottle.size()) {
                        c_sessionFrameThrottle.resize(currentTarget + 1, 0);
                    }
                    c_sessionFrameThrottle[currentTarget] = c_frameThrottle ? 1 : 0;
                }
                break;
            }
            case 5: { // Hiển thị FPS
                c_showFpsPosition = (c_showFpsPosition + dir + 5) % 5;
                break;
            }
            case 6: // Loại phím di chuyển
                c_dpadMode = 1 - c_dpadMode;
                if (currentTarget >= 0 && currentTarget < (int)c_sessionDpadModes.size()) {
                    c_sessionDpadModes[currentTarget] = c_dpadMode;
                }
                break;
            case 7: // Loại phím OK
                c_okKeyMode = 1 - c_okKeyMode;
                if (currentTarget >= 0 && currentTarget < (int)c_sessionOkKeyModes.size()) {
                    c_sessionOkKeyModes[currentTarget] = c_okKeyMode;
                }
                break;
            case 8: // Hoán đổi 0 và 2 (up) - theo từng game
                c_swap0And2 = !c_swap0And2;
                if (currentTarget >= 0) {
                    if (currentTarget >= (int)c_sessionSwap0And2.size()) {
                        c_sessionSwap0And2.resize(currentTarget + 1, 0);
                    }
                    c_sessionSwap0And2[currentTarget] = c_swap0And2 ? 1 : 0;
                }
                break;
            case 9: // Thiết lập bàn phím
                break;
            case 10: // Hiển thị mã phím
                c_showKey = !c_showKey;
                break;
        }
    } else if (c_menuLevel == MENU_LEVEL_RMS) {
        if (c_submenuRmsIndex == 1 && right) {
            scan_rms_backup_files();
            c_menuLevel = MENU_LEVEL_RMS_LIST;
            selected_rms_file_idx = 0;
            anim_rms_list_scroll = 0.0f;
            anim_window_offset_y = -8.0f;
        }
    } else if (c_menuLevel == MENU_LEVEL_CHEAT) {
        if (c_cheatSelectedIndex < 0) {
            if (dir > 0) c_cheatSelectedIndex = -1; // Right -> Quét mới
            else c_cheatSelectedIndex = -2;         // Left -> Lọc tiếp
        }
    }
}

inline void draw_confirm_dialog(SDL_Renderer* renderer) {
    if (confirm_dialog_type == CONFIRM_NONE) return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 210);
    SDL_RenderFillRect(renderer, NULL);

    SDL_Rect box = { 70, 150, 500, 160 };
    ui_draw_rounded_box(renderer, box, 10, UITheme::CARD_BG);
    
    SDL_Color border_col = (confirm_dialog_type == CONFIRM_DELETE_GAME || confirm_dialog_type == CONFIRM_EXIT_APP) ? UITheme::ACCENT_RED : UITheme::ACCENT_CYAN;
    ui_draw_rounded_border(renderer, box, 10, border_col);
    SDL_Rect inner_box = { box.x + 2, box.y + 2, box.w - 4, box.h - 4 };
    ui_draw_rounded_border(renderer, inner_box, 9, UITheme::CARD_BORDER);

    std::string title = "";
    if (confirm_dialog_type == CONFIRM_CLOSE_GAME) {
        title = "ĐÓNG GAME ĐANG CHẠY?";
        draw_string(renderer, title, box.x + 24, box.y + 20, 1, UITheme::ACCENT_GOLD);
    } else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
        title = "XÓA GAME KHỎI MENU?";
        draw_string(renderer, title, box.x + 24, box.y + 20, 1, UITheme::ACCENT_RED);
    } else if (confirm_dialog_type == CONFIRM_EXIT_APP) {
        title = "THOÁT J2ME?";
        draw_string(renderer, title, box.x + 24, box.y + 20, 1, UITheme::ACCENT_RED);
        draw_string(renderer, "Bạn có chắc chắn muốn thoát giả lập?", box.x + 24, box.y + 56, 1, UITheme::TEXT_SECONDARY);
    } else if (confirm_dialog_type == CONFIRM_CLEAR_RMS) {
        title = "XÓA DỮ LIỆU GAME (RMS)?";
        draw_string(renderer, title, box.x + 24, box.y + 20, 1, UITheme::ACCENT_RED);
        draw_string(renderer, "Dữ liệu game sẽ bị xóa!", box.x + 24, box.y + 56, 1, UITheme::TEXT_SECONDARY);
    } else if (confirm_dialog_type == CONFIRM_DELETE_RMS_FILE) {
        title = "XÓA FILE SAO LƯU?";
        draw_string(renderer, title, box.x + 24, box.y + 20, 1, UITheme::ACCENT_RED);
    }

    if (confirm_dialog_type != CONFIRM_EXIT_APP && confirm_dialog_type != CONFIRM_CLEAR_RMS) {
        std::string name_disp = confirm_target_name;
        if (get_string_width(renderer, name_disp, 1) > box.w - 48) {
            while (name_disp.length() > 3 && get_string_width(renderer, name_disp + "...", 1) > box.w - 48) {
                utf8_pop_back(name_disp);
            }
            name_disp += "...";
        }
        draw_string(renderer, name_disp, box.x + 24, box.y + 56, 1, UITheme::ACCENT_CYAN);
    }

    int footer_y = box.y + box.h - 38;
    ui_draw_keycap_hint(renderer, "A", "Xác nhận", box.x + 130, footer_y);
    ui_draw_keycap_hint(renderer, "B", "Hủy", box.x + 290, footer_y);
}

inline void draw_menu_ui(SDL_Renderer* renderer) {
    SDL_Rect menu_box = { 24, (int)(16 + anim_window_offset_y + 0.5f), 592, 448 };

    if (c_menuLevel == MENU_LEVEL_MAIN) {
        ui_draw_window_frame(renderer, menu_box, "FREEJ2ME", "GLES 3.2");

        // Horizontal Game Browser Strip (matches "Trình duyệt game Java" card style, horizontal scroll)
        SDL_Rect clip_rect = { 40, (int)(58 + anim_window_offset_y + 0.5f), 560, 86 };
        SDL_RenderSetClipRect(renderer, &clip_rect);

        int icon_size = 66;
        int col_spacing = 82;
        int center_x = 320;
        float start_x = (float)center_x - (anim_switcher_x * (float)col_spacing) - (float)icon_size / 2.0f;
        int icon_y = (int)(68 + anim_window_offset_y + 0.5f);

        for (int i = 0; i <= c_sessionCount; i++) {
            int x = (int)(start_x + i * col_spacing + 0.5f);
            if (x + icon_size < 32 || x > 608) continue;

            SDL_Rect card_rect = { x - 2, icon_y - 2, icon_size + 4, icon_size + 4 };
            ui_draw_rounded_box(renderer, card_rect, 6, UITheme::CARD_SURFACE);
            ui_draw_rounded_border(renderer, card_rect, 6, UITheme::CARD_BORDER);

            SDL_Rect dest_rect = { x, icon_y, icon_size, icon_size };
            if (i == 0) {
                bool add_focused = (c_menuSelectedIndex == 0 && c_switcherIndex == 0);
                ui_draw_add_game_tile(renderer, dest_rect, add_focused);
            } else {
                int sess_idx = i - 1;
                if (sess_idx < (int)c_sessionTextures.size() && c_sessionTextures[sess_idx] != nullptr) {
                    SDL_RenderCopy(renderer, c_sessionTextures[sess_idx], NULL, &dest_rect);
                } else {
                    std::string label = (sess_idx < (int)c_sessionNames.size()) ? c_sessionNames[sess_idx] : ("G" + std::to_string(sess_idx + 1));
                    ui_draw_java_placeholder_icon(renderer, dest_rect, label);
                }

                // Simple colored LED dot per game: Active (Blue), Background (Yellow), Paused (Smoky Gray)
                bool sess_bg = (sess_idx >= 0 && sess_idx < (int)c_sessionRunInBackground.size() && c_sessionRunInBackground[sess_idx] != 0);
                SessionLedStatus led = LED_STATUS_PAUSED;
                if (sess_idx == c_sessionIndex) {
                    led = LED_STATUS_ACTIVE;
                } else if (sess_bg) {
                    led = LED_STATUS_BACKGROUND;
                }
                ui_draw_session_status_led(renderer, x, icon_y, icon_size, icon_size, led);
            }
        }

        // Sharp Java-Grid selection frame when switcher row is focused
        if (c_menuSelectedIndex == 0) {
            ui_draw_grid_selection_frame(renderer, center_x - icon_size / 2, icon_y, icon_size);
        }

        SDL_RenderSetClipRect(renderer, NULL);

        // Full-width game name row under switcher (only a tiny LED dot + full game name, no status text)
        int info_y = (int)(150 + anim_window_offset_y + 0.5f);
        std::string focus_name = "";
        bool show_led_dot = false;
        SDL_Color led_col = UITheme::TEXT_MUTED;

        int disp_idx = (c_menuSelectedIndex == 0) ? c_switcherIndex : (c_sessionIndex + 1);
        if (disp_idx == 0) {
            focus_name = "Thêm game mới";
        } else {
            int sess_idx = disp_idx - 1;
            if (sess_idx >= 0 && sess_idx < (int)c_sessionNames.size()) {
                focus_name = c_sessionNames[sess_idx];
            }
            show_led_dot = true;
            bool sess_bg = (sess_idx >= 0 && sess_idx < (int)c_sessionRunInBackground.size() && c_sessionRunInBackground[sess_idx] != 0);
            SessionLedStatus led = LED_STATUS_PAUSED;
            if (sess_idx == c_sessionIndex) led = LED_STATUS_ACTIVE;
            else if (sess_bg) led = LED_STATUS_BACKGROUND;
            led_col = ui_get_led_color(led);
        }

        int max_name_w = show_led_dot ? 536 : 552;
        std::string orig_name = focus_name;
        while (focus_name.length() > 3 && get_string_width(renderer, focus_name + "...", 1) > max_name_w) {
            utf8_pop_back(focus_name);
        }
        if (focus_name != orig_name) {
            focus_name += "...";
        }

        int name_w = get_string_width(renderer, focus_name, 1);
        int total_w = show_led_dot ? (name_w + 14) : name_w;
        int start_draw_x = 320 - total_w / 2;
        if (show_led_dot) {
            SDL_Rect dot = { start_draw_x, info_y + 5, 8, 8 };
            ui_draw_rounded_box(renderer, dot, 4, led_col);
            draw_string(renderer, focus_name, start_draw_x + 14, info_y, 1, (c_menuSelectedIndex == 0) ? UITheme::TEXT_PRIMARY : UITheme::TEXT_SECONDARY);
        } else {
            draw_string(renderer, focus_name, start_draw_x, info_y, 1, (c_menuSelectedIndex == 0) ? UITheme::ACCENT_CYAN : UITheme::TEXT_SECONDARY);
        }

        char speed_buf[32];
        if (c_speedMultiplier == (int)c_speedMultiplier) sprintf(speed_buf, "x%d", (int)c_speedMultiplier);
        else sprintf(speed_buf, "x%.1f", c_speedMultiplier);

        struct MainMenuItem {
            std::string label;
            std::string desc;
            std::string value;
            bool is_toggle;
            bool toggle_state;
            bool is_arrow;
        };

        MainMenuItem items[] = {
            { "", "", "", false, false, false },
            { "Tốc độ game", "", speed_buf, false, false, false },
            { "Chạy dưới nền", "", c_runInBackground ? "Bật" : "Tắt", true, c_runInBackground, false },
            { "Cài đặt", "Hiển thị, Điều khiển", "", false, false, true },
            { "Lưu/Tải dữ liệu", "Sao lưu, Phục hồi, Xóa", "", false, false, true },
            { "Công cụ Cheat", "Tìm & sửa giá trị bộ nhớ", "", false, false, true },
            { "Thoát J2ME", "", "", false, false, true }
        };

        int opt_x = 280;
        int row_height = 38;
        int card_height = 34;

        SDL_Rect list_clip = { 40, (int)(176 + anim_window_offset_y + 0.5f), 560, 236 };
        SDL_RenderSetClipRect(renderer, &list_clip);

        if (anim_menu_alpha > 0.02f && c_menuSelectedIndex >= 1) {
            int sel_bar_y = (int)(anim_menu_y - anim_main_menu_scroll + anim_window_offset_y + 0.5f);
            ui_draw_selection_bar(renderer, 40, sel_bar_y, 560, card_height);
        }

        for (int i = 1; i <= 6; i++) {
            int y = (int)(178 + (i - 1) * row_height - anim_main_menu_scroll + anim_window_offset_y + 0.5f);
            bool is_sel = (i == c_menuSelectedIndex);
            std::string val_or_desc = items[i].is_arrow ? items[i].desc : items[i].value;
            ui_draw_menu_row(renderer, 40, y, 560, card_height, items[i].label, val_or_desc, opt_x, is_sel, items[i].is_toggle, items[i].toggle_state, items[i].is_arrow, false);
        }

        SDL_RenderSetClipRect(renderer, NULL);

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        if (c_menuSelectedIndex == 0 && c_switcherIndex > 0) {
            ui_draw_keycap_hint(renderer, "B", "Thoát", 80, footer_y);
            ui_draw_keycap_hint(renderer, "X", "Đóng", 250, footer_y, UITheme::ACCENT_RED);
            ui_draw_keycap_hint(renderer, "A", "Chọn", 420, footer_y);
        } else {
            ui_draw_keycap_hint(renderer, "A", "Chọn", 80, footer_y);
            ui_draw_keycap_hint(renderer, "B", "Thoát", 250, footer_y);
            ui_draw_keycap_hint(renderer, "Start", "Áp dụng", 420, footer_y);
        }

    } else if (c_menuLevel == MENU_LEVEL_SETTINGS) {
        ui_draw_window_frame(renderer, menu_box, "CẤU HÌNH CÀI ĐẶT", "Menu > Cài đặt");

        std::string rotation_str = std::to_string(c_rotation * 90) + " độ";
        std::string resolution_str = RESOLUTION_PRESETS[c_resolutionIndex].label;
        std::string showfps_str = (c_showFpsPosition > 0) ? ("Vị trí " + std::to_string(c_showFpsPosition)) : "Tắt";
        static const char* SHADER_LABELS[4] = { "Gốc (Nearest)", "Cân bằng nét (Pixellate)", "Mềm (Linear)", "Mượt 2D (xBR)" };
        std::string shader_str = SHADER_LABELS[(c_scaleQuality >= 0 && c_scaleQuality < 4) ? c_scaleQuality : 1];

        struct SubMenuItem {
            std::string label;
            std::string value;
            bool is_toggle;
            bool toggle_state;
        };

        SubMenuItem items[] = {
            { "Độ phân giải", resolution_str, false, false },
            { "Xoay màn hình", rotation_str, false, false },
            { "Bộ lọc hình ảnh", shader_str, false, false },
            { "Tăng tốc 2D (GPU)", "", true, c_gpu2d },
            { "Hãm tốc (24 FPS)", "", true, c_frameThrottle },
            { "Hiển thị FPS", showfps_str, false, false },
            { "Loại phím di chuyển", (c_dpadMode == 1 ? "Phím số 2 4 6 8" : "Phím điều hướng"), false, false },
            { "Loại phím OK", (c_okKeyMode == 1 ? "Phím số 5" : "Phím giữa"), false, false },
            { "Hoán đổi 0 và 2 (up)", "", true, c_swap0And2 },
            { "Thiết lập bàn phím", "Nhấn A", false, false },
            { "Hiển thị mã phím", "", true, c_showKey }
        };

        int opt_x = 280;
        int card_height = 34;

        SDL_Rect view_clip = { 38, (int)(54 + anim_window_offset_y + 0.5f), 564, 360 };
        SDL_RenderSetClipRect(renderer, &view_clip);

        int h1_y = (int)(56 + 6 - anim_settings_scroll + anim_window_offset_y + 0.5f);
        draw_string(renderer, "HIỂN THỊ", 46, h1_y, 1, UITheme::ACCENT_CYAN);
        int h1_tw = get_string_width(renderer, "HIỂN THỊ", 1);
        SDL_SetRenderDrawColor(renderer, 38, 48, 66, 255);
        SDL_RenderDrawLine(renderer, 46 + h1_tw + 12, h1_y + 8, 588, h1_y + 8);

        int h2_y = (int)(56 + 266 - anim_settings_scroll + anim_window_offset_y + 0.5f);
        draw_string(renderer, "ĐIỀU KHIỂN", 46, h2_y, 1, UITheme::ACCENT_CYAN);
        int h2_tw = get_string_width(renderer, "ĐIỀU KHIỂN", 1);
        SDL_SetRenderDrawColor(renderer, 38, 48, 66, 255);
        SDL_RenderDrawLine(renderer, 46 + h2_tw + 12, h2_y + 8, 588, h2_y + 8);

        int sel_bar_y = (int)(56 + get_settings_raw_y(c_submenuSettingsIndex) - anim_settings_scroll + anim_window_offset_y + 0.5f);
        ui_draw_selection_bar(renderer, 40, sel_bar_y, 548, card_height);

        for (int i = 0; i < 11; i++) {
            int y = (int)(56 + get_settings_raw_y(i) - anim_settings_scroll + anim_window_offset_y + 0.5f);
            bool is_sel = (i == c_submenuSettingsIndex);
            ui_draw_menu_row(renderer, 40, y, 548, card_height, items[i].label, items[i].value, opt_x, is_sel, items[i].is_toggle, items[i].toggle_state, false, false);
        }

        ui_draw_scrollbar(renderer, 592, (int)(56 + anim_window_offset_y + 0.5f), 356, 496, 356, anim_settings_scroll);

        SDL_RenderSetClipRect(renderer, NULL);

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        ui_draw_keycap_hint(renderer, "A", "Chọn / Đổi", 60, footer_y, UITheme::ACCENT_CYAN);
        ui_draw_keycap_hint(renderer, "B", "Trở lại", 250, footer_y);
        ui_draw_keycap_hint(renderer, "Start", "Áp dụng", 420, footer_y);

    } else if (c_menuLevel == MENU_LEVEL_RMS) {
        ui_draw_window_frame(renderer, menu_box, "LƯU / TẢI DỮ LIỆU", "Menu > Dữ liệu");

        struct SubMenuItem {
            std::string label;
            std::string desc;
            bool is_arrow;
        };

        SubMenuItem items[] = {
            { "Tạo file lưu", "Lưu dữ liệu game hiện tại thành bản backup mới", true },
            { "Đọc file lưu", "Khôi phục dữ liệu game từ bản backup đã lưu", true },
            { "Xóa dữ liệu", "Xóa sạch toàn bộ dữ liệu game hiện tại", true },
            { "Cheat RMS", "Tìm và chỉnh sửa giá trị trực tiếp trong file lưu RMS", true }
        };

        int start_y = 74;
        int row_height = 56;
        int opt_x = 280;

        int sel_bar_y = (int)(anim_rms_y + anim_window_offset_y + 0.5f);
        ui_draw_selection_bar(renderer, 44, sel_bar_y, 552, row_height - 8);

        for (int i = 0; i < 4; i++) {
            int y = (int)(start_y + i * row_height + anim_window_offset_y + 0.5f);
            bool is_sel = (i == c_submenuRmsIndex);
            ui_draw_menu_row(renderer, 44, y, 552, row_height - 8, items[i].label, items[i].desc, opt_x, is_sel, false, false, items[i].is_arrow, false);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        ui_draw_keycap_hint(renderer, "A", "Chọn", 140, footer_y, UITheme::ACCENT_CYAN);
        ui_draw_keycap_hint(renderer, "B", "Thoát", 380, footer_y);

    } else if (c_menuLevel == MENU_LEVEL_RMS_LIST) {
        std::string badge = std::to_string(c_rmsFilesList.size()) + " Bản lưu";
        ui_draw_window_frame(renderer, menu_box, "CHỌN BẢN LƯU ĐỂ PHỤC HỒI", badge);

        SDL_Rect list_area = { 44, (int)(64 + anim_window_offset_y + 0.5f), 552, 340 };
        ui_draw_rounded_box(renderer, list_area, 6, SDL_Color{ 14, 18, 28, 255 });
        ui_draw_rounded_border(renderer, list_area, 6, UITheme::CARD_BORDER);

        if (c_rmsFilesList.empty()) {
            draw_string_centered(renderer, "Chưa có file lưu nào trong thư mục .rms!", 320, (int)(230 + anim_window_offset_y + 0.5f), 1, UITheme::TEXT_MUTED);
        } else {
            SDL_Rect clip_rect = { 46, (int)(66 + anim_window_offset_y + 0.5f), 548, 336 };
            SDL_RenderSetClipRect(renderer, &clip_rect);

            int item_height = 56;
            int num_items = (int)c_rmsFilesList.size();

            for (int i = 0; i < num_items; i++) {
                int item_y = (int)(72 + (i - anim_rms_list_scroll) * item_height + anim_window_offset_y + 0.5f);
                bool is_visible = (item_y + item_height >= (int)(60 + anim_window_offset_y) && item_y <= (int)(410 + anim_window_offset_y));
                if (!is_visible) continue;

                SDL_Rect item_rect = { 54, item_y, 532, item_height - 6 };
                bool is_sel = (i == selected_rms_file_idx);

                if (is_sel) {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 20, 48, 80, 255 });
                    ui_draw_rounded_border(renderer, item_rect, 6, UITheme::ACCENT_CYAN);
                    SDL_Rect pill = { item_rect.x + 3, item_rect.y + 4, 4, item_rect.h - 8 };
                    ui_draw_rounded_box(renderer, pill, 2, UITheme::ACCENT_CYAN);
                } else {
                    ui_draw_rounded_box(renderer, item_rect, 6, SDL_Color{ 18, 24, 36, 255 });
                    ui_draw_rounded_border(renderer, item_rect, 6, SDL_Color{ 35, 46, 68, 255 });
                }

                std::string disp_name = c_rmsFilesList[i];
                if (disp_name.length() > 4 && disp_name.substr(disp_name.length() - 4) == ".tar") {
                    disp_name = disp_name.substr(0, disp_name.length() - 4);
                }

                SDL_Color name_col = is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_PRIMARY;
                draw_string(renderer, disp_name, 68, item_y + 18, 1, name_col);

                std::string tag_str = "[" + std::to_string(i + 1) + "/" + std::to_string(num_items) + "]";
                int tag_w = get_string_width(renderer, tag_str, 1);
                draw_string(renderer, tag_str, item_rect.x + item_rect.w - tag_w - 16, item_y + 18, 1, UITheme::TEXT_MUTED);
            }

            if (num_items > 6) {
                ui_draw_scrollbar(renderer, 590, (int)(72 + anim_window_offset_y + 0.5f), 324, num_items, 6, anim_rms_list_scroll);
            }

            SDL_RenderSetClipRect(renderer, NULL);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        if (!c_rmsFilesList.empty()) {
            ui_draw_keycap_hint(renderer, "A", "Nạp & Chạy", 80, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "X", "Xóa", 250, footer_y, UITheme::ACCENT_RED);
            ui_draw_keycap_hint(renderer, "B", "Quay lại", 420, footer_y);
        } else {
            ui_draw_keycap_hint(renderer, "B", "Quay lại", 250, footer_y);
        }
    } else if (c_menuLevel == MENU_LEVEL_CHEAT) {
        draw_cheat_menu_ui(renderer, menu_box, anim_window_offset_y);
    } else if (c_menuLevel == MENU_LEVEL_RMS_CHEAT) {
        draw_rms_cheat_menu_ui(renderer, menu_box, anim_window_offset_y);
    }

    draw_confirm_dialog(renderer);
}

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

inline void menu_dispatch_action(MenuAction act) {
    if (act == ACT_NONE) return;

    if (confirm_dialog_type != CONFIRM_NONE) {
        if (act == ACT_SELECT || act == ACT_APPLY) {
            if (confirm_dialog_type == CONFIRM_CLOSE_GAME) {
                if (confirm_target_idx >= 0 && confirm_target_idx < (int)c_sessionNames.size()) {
                    log_session_event("GAME_CLOSE", "User", "Closed session %d: %s via Switcher", confirm_target_idx, c_sessionNames[confirm_target_idx].c_str());
                    sendCommandToJava(0x0E, confirm_target_idx);
                    c_sessionNames.erase(c_sessionNames.begin() + confirm_target_idx);
                    if (confirm_target_idx < (int)c_sessionTextures.size()) {
                        if (c_sessionTextures[confirm_target_idx]) SDL_DestroyTexture(c_sessionTextures[confirm_target_idx]);
                        c_sessionTextures.erase(c_sessionTextures.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)c_sessionPresetRotations.size()) {
                        c_sessionPresetRotations.erase(c_sessionPresetRotations.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)c_sessionPresetScaleQualities.size()) {
                        c_sessionPresetScaleQualities.erase(c_sessionPresetScaleQualities.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)c_sessionSpeeds.size()) {
                        c_sessionSpeeds.erase(c_sessionSpeeds.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)c_sessionResolutions.size()) {
                        c_sessionResolutions.erase(c_sessionResolutions.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)c_sessionRunInBackground.size()) {
                        c_sessionRunInBackground.erase(c_sessionRunInBackground.begin() + confirm_target_idx);
                    }
                    orig_sessionPresetRotations = c_sessionPresetRotations;
                    orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
                    orig_sessionSpeeds = c_sessionSpeeds;
                    orig_sessionResolutions = c_sessionResolutions;
                    orig_sessionRunInBackground = c_sessionRunInBackground;

                    c_sessionCount = (int)c_sessionNames.size();
                    if (c_switcherIndex > c_sessionCount) {
                        c_switcherIndex = c_sessionCount;
                    }
                    if (c_sessionCount == 0) {
                        c_switcherIndex = 0;
                        c_sessionIndex = -1;
                        orig_sessionIndex = -1;
                        menu_active = true;
                        new_game_menu_active = true;
                        scan_new_games(mRenderer);
                    }
                }
                confirm_dialog_type = CONFIRM_NONE;
            } else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
                if (confirm_target_idx >= 0 && confirm_target_idx < (int)new_game_files.size()) {
                    std::string root = c_rootPath;
                    if (root.empty()) root = "/mnt/mmc/ROMS/J2ME";
                    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) root.pop_back();

                    std::string filepath = root + "/" + new_game_files[confirm_target_idx];
                    std::string game_name = new_game_names[confirm_target_idx];
                    remove(filepath.c_str());
                    log_session_event("GAME_DELETE", "User", "Deleted ROM: %s", filepath.c_str());

                    std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + game_name + ".bmp";
                    remove(bmp_path.c_str());
                    std::string png_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + game_name + ".png";
                    remove(png_path.c_str());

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

                    if (confirm_target_idx < (int)new_game_textures.size()) {
                        if (new_game_textures[confirm_target_idx]) {
                            SDL_DestroyTexture(new_game_textures[confirm_target_idx]);
                        }
                        new_game_textures.erase(new_game_textures.begin() + confirm_target_idx);
                    }
                    new_game_files.erase(new_game_files.begin() + confirm_target_idx);
                    new_game_names.erase(new_game_names.begin() + confirm_target_idx);
                    if (confirm_target_idx < (int)new_game_icon_requested.size()) {
                        new_game_icon_requested.erase(new_game_icon_requested.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)new_game_icon_check_time.size()) {
                        new_game_icon_check_time.erase(new_game_icon_check_time.begin() + confirm_target_idx);
                    }
                    if (confirm_target_idx < (int)new_game_icon_request_time.size()) {
                        new_game_icon_request_time.erase(new_game_icon_request_time.begin() + confirm_target_idx);
                    }

                    if (new_game_files.empty()) {
                        selected_new_game_idx = 0;
                    } else if (selected_new_game_idx >= (int)new_game_files.size()) {
                        selected_new_game_idx = (int)new_game_files.size() - 1;
                    }
                }
                confirm_dialog_type = CONFIRM_NONE;
            } else if (confirm_dialog_type == CONFIRM_EXIT_APP) {
                confirm_dialog_type = CONFIRM_NONE;
                menu_active = false;
                capturing = false;
                sendQuitEvent();
                exit(0);
            } else if (confirm_dialog_type == CONFIRM_CLEAR_RMS) {
                confirm_dialog_type = CONFIRM_NONE;
                sendCommandToJava(0x15, 0); // CMD_CLEAR_RMS
                apply_and_close_menu();
            } else if (confirm_dialog_type == CONFIRM_DELETE_RMS_FILE) {
                if (selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
                    std::string root = c_rootPath;
                    if (root.empty()) root = "/mnt/mmc/ROMS/J2ME";
                    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) root.pop_back();

                    std::string game_name = "";
                    int target_sess = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
                    if (target_sess >= 0 && target_sess < (int)c_sessionNames.size()) {
                        game_name = c_sessionNames[target_sess];
                    }
                    if (!game_name.empty()) {
                        std::string rms_path = root + "/.rms/" + game_name + "/" + c_rmsFilesList[selected_rms_file_idx];
                        remove(rms_path.c_str());
                    }
                    c_rmsFilesList.erase(c_rmsFilesList.begin() + selected_rms_file_idx);
                    if (selected_rms_file_idx >= (int)c_rmsFilesList.size()) {
                        selected_rms_file_idx = std::max(0, (int)c_rmsFilesList.size() - 1);
                    }
                }
                confirm_dialog_type = CONFIRM_NONE;
            }
        } else if (act == ACT_BACK) {
            confirm_dialog_type = CONFIRM_NONE;
        }
        return;
    }

    if (move_game_dialog_active) {
        if (act == ACT_UP) {
            selected_folder_idx = std::max(0, selected_folder_idx - 1);
        } else if (act == ACT_DOWN) {
            selected_folder_idx = std::min((int)move_dialog_items.size() - 1, selected_folder_idx + 1);
        } else if (act == ACT_SELECT || act == ACT_APPLY) {
            execute_move_game();
        } else if (act == ACT_BACK) {
            move_game_dialog_active = false;
        }
        return;
    }

    if (new_game_menu_active) {
        int num_cols = 6;
        if (act == ACT_UP) {
            selected_new_game_idx = std::max(0, selected_new_game_idx - num_cols);
        } else if (act == ACT_DOWN) {
            selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + num_cols);
        } else if (act == ACT_LEFT) {
            selected_new_game_idx = std::max(0, selected_new_game_idx - 1);
        } else if (act == ACT_RIGHT) {
            selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + 1);
        } else if (act == ACT_SELECT) {
            if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
                last_selected_game_name = new_game_names[selected_new_game_idx];
                sendCommandToJava(0x0C, selected_new_game_idx);
                apply_and_close_menu();
            }
        } else if (act == ACT_ACTION_X) {
            if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
                confirm_dialog_type = CONFIRM_DELETE_GAME;
                confirm_target_idx = selected_new_game_idx;
                confirm_target_name = new_game_names[selected_new_game_idx];
            }
        } else if (act == ACT_ACTION_Y) {
            if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
                open_move_game_dialog(selected_new_game_idx);
            }
        } else if (act == ACT_BACK) {
            if (c_sessionCount > 0) {
                new_game_menu_active = false;
                anim_window_offset_y = 8.0f;
            } else {
                cancel_and_close_menu();
            }
        }
        return;
    }

    // Normal menus
    if (c_menuLevel == MENU_LEVEL_MAIN) {
        if (act == ACT_UP) c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 7) % 7;
        else if (act == ACT_DOWN) c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 7;
        else if (act == ACT_LEFT) handle_menu_change(false);
        else if (act == ACT_RIGHT) handle_menu_change(true);
        else if (act == ACT_SELECT) {
            switch (c_menuSelectedIndex) {
                case 0:
                    if (c_switcherIndex == 0) {
                        scan_new_games(mRenderer);
                        new_game_menu_active = true;
                        anim_window_offset_y = -10.0f;
                    } else {
                        apply_and_close_menu();
                    }
                    break;
                case 1: // Tốc độ game
                    handle_menu_change(true);
                    break;
                case 2: // Chạy ẩn dưới nền (theo từng game)
                    c_runInBackground = !c_runInBackground;
                    {
                        int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
                        if (currentTarget >= 0) {
                            if (currentTarget >= (int)c_sessionRunInBackground.size()) {
                                c_sessionRunInBackground.resize(currentTarget + 1, 0);
                            }
                            c_sessionRunInBackground[currentTarget] = c_runInBackground ? 1 : 0;
                        }
                    }
                    break;
                case 3: // Cài đặt
                    c_menuLevel = MENU_LEVEL_SETTINGS;
                    c_submenuSettingsIndex = 0;
                    anim_settings_scroll = 0.0f;
                    anim_window_offset_y = -8.0f;
                    break;
                case 4: // Lưu/Tải dữ liệu
                    c_menuLevel = MENU_LEVEL_RMS;
                    c_submenuRmsIndex = 0;
                    anim_rms_y = 100.0f;
                    anim_window_offset_y = -8.0f;
                    break;
                case 5: // Công cụ Cheat
                    load_cheat_fields();
                    c_menuLevel = MENU_LEVEL_CHEAT;
                    anim_window_offset_y = -8.0f;
                    break;
                case 6: // Thoát J2ME
                    confirm_dialog_type = CONFIRM_EXIT_APP;
                    break;
            }
        } else if (act == ACT_ACTION_X) {
            if (c_menuSelectedIndex == 0 && c_switcherIndex > 0) {
                int target_idx = c_switcherIndex - 1;
                if (target_idx >= 0 && target_idx < (int)c_sessionNames.size()) {
                    confirm_dialog_type = CONFIRM_CLOSE_GAME;
                    confirm_target_idx = target_idx;
                    confirm_target_name = c_sessionNames[target_idx];
                }
            }
        } else if (act == ACT_APPLY) {
            apply_and_close_menu();
        } else if (act == ACT_BACK) {
            cancel_and_close_menu();
        }
    } else if (c_menuLevel == MENU_LEVEL_SETTINGS) {
        if (act == ACT_UP) c_submenuSettingsIndex = (c_submenuSettingsIndex - 1 + 11) % 11;
        else if (act == ACT_DOWN) c_submenuSettingsIndex = (c_submenuSettingsIndex + 1) % 11;
        else if (act == ACT_LEFT) handle_menu_change(false);
        else if (act == ACT_RIGHT) handle_menu_change(true);
        else if (act == ACT_SELECT) {
            if (c_submenuSettingsIndex == 2) {
                c_scaleQuality = (c_scaleQuality + 1) % 4;
                for (size_t s = 0; s < c_sessionPresetScaleQualities.size(); s++) {
                    if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                        c_sessionPresetScaleQualities[s][c_resolutionIndex] = c_scaleQuality;
                    }
                }
            } else if (c_submenuSettingsIndex == 3) {
                c_gpu2d = !c_gpu2d;
            } else if (c_submenuSettingsIndex == 4 || c_submenuSettingsIndex == 8) {
                handle_menu_change(true);
            } else if (c_submenuSettingsIndex == 9) {
                sendCommandToJava(0x0A, 0); // CMD_SHOW_KEY_CONFIG
                apply_and_close_menu();
            } else if (c_submenuSettingsIndex == 10) {
                c_showKey = !c_showKey;
            } else {
                handle_menu_change(true);
            }
        } else if (act == ACT_APPLY) {
            apply_and_close_menu();
        } else if (act == ACT_BACK) {
            c_menuLevel = MENU_LEVEL_MAIN;
            anim_window_offset_y = 8.0f;
        }
    } else if (c_menuLevel == MENU_LEVEL_RMS) {
        if (act == ACT_UP) c_submenuRmsIndex = (c_submenuRmsIndex - 1 + 4) % 4;
        else if (act == ACT_DOWN) c_submenuRmsIndex = (c_submenuRmsIndex + 1) % 4;
        else if (act == ACT_SELECT) {
            if (c_submenuRmsIndex == 0) {
                sendCommandToJava(0x13, 0); // CMD_CREATE_RMS_BACKUP
                apply_and_close_menu();
            } else if (c_submenuRmsIndex == 1) {
                scan_rms_backup_files();
                c_menuLevel = MENU_LEVEL_RMS_LIST;
                selected_rms_file_idx = 0;
                anim_rms_list_scroll = 0.0f;
                anim_window_offset_y = -8.0f;
            } else if (c_submenuRmsIndex == 2) {
                confirm_dialog_type = CONFIRM_CLEAR_RMS;
            } else if (c_submenuRmsIndex == 3) {
                load_rms_cheat_fields();
                c_menuLevel = MENU_LEVEL_RMS_CHEAT;
                anim_window_offset_y = -8.0f;
            }
        } else if (act == ACT_BACK) {
            c_menuLevel = MENU_LEVEL_MAIN;
            anim_window_offset_y = 8.0f;
        }
    } else if (c_menuLevel == MENU_LEVEL_RMS_LIST) {
        if (act == ACT_UP) selected_rms_file_idx = std::max(0, selected_rms_file_idx - 1);
        else if (act == ACT_DOWN) selected_rms_file_idx = std::min((int)c_rmsFilesList.size() - 1, selected_rms_file_idx + 1);
        else if (act == ACT_SELECT) {
            if (selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
                sendCommandToJava(0x14, selected_rms_file_idx); // CMD_LOAD_RMS_BACKUP
                apply_and_close_menu();
            }
        } else if (act == ACT_ACTION_X) {
            if (selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
                confirm_dialog_type = CONFIRM_DELETE_RMS_FILE;
                confirm_target_name = c_rmsFilesList[selected_rms_file_idx];
            }
        } else if (act == ACT_BACK) {
            c_menuLevel = MENU_LEVEL_RMS;
            anim_window_offset_y = 8.0f;
        }
    } else if (c_menuLevel == MENU_LEVEL_CHEAT) {
        if (c_cheatCalcActive) {
            handle_cheat_calc_action(act);
            return;
        }
        if (c_cheatScanCount == 0) {
            if (act == ACT_UP || act == ACT_DOWN) {
                c_cheatScanMode = (c_cheatScanMode == CHEAT_SCAN_EXACT) ? CHEAT_SCAN_FUZZY_INIT : CHEAT_SCAN_EXACT;
            } else if (act == ACT_SELECT) {
                if (c_cheatScanMode == CHEAT_SCAN_EXACT) {
                    open_cheat_calculator(CALC_CTX_FIRST_SCAN, c_cheatTargetValue);
                } else {
                    execute_first_scan(CHEAT_SCAN_FUZZY_INIT, 0);
                }
            } else if (act == ACT_BACK) {
                c_menuLevel = MENU_LEVEL_MAIN;
                anim_window_offset_y = 8.0f;
            }
        } else if (c_cheatFilterEditing) {
            if (act == ACT_UP) {
                c_cheatScanMode = (c_cheatScanMode - 1 + 5) % 5;
            } else if (act == ACT_DOWN) {
                c_cheatScanMode = (c_cheatScanMode + 1) % 5;
            } else if (act == ACT_SELECT) {
                if (c_cheatScanMode == CHEAT_SCAN_EXACT) {
                    open_cheat_calculator(CALC_CTX_NEXT_SCAN, c_cheatTargetValue);
                } else {
                    execute_next_scan(c_cheatScanMode, c_cheatTargetValue);
                }
            } else if (act == ACT_BACK) {
                c_cheatFilterEditing = false;
            }
        } else if (c_cheatSelectedIndex < 0) {
            if (act == ACT_LEFT) c_cheatSelectedIndex = -2;
            else if (act == ACT_RIGHT) c_cheatSelectedIndex = -1;
            else if (act == ACT_DOWN && !c_cheatCandidates.empty()) c_cheatSelectedIndex = 0;
            else if (act == ACT_SELECT) {
                if (c_cheatSelectedIndex == -2) {
                    c_cheatFilterEditing = true;
                } else if (c_cheatSelectedIndex == -1) {
                    reset_cheat_search();
                }
            } else if (act == ACT_BACK) {
                c_menuLevel = MENU_LEVEL_MAIN;
                anim_window_offset_y = 8.0f;
            }
        } else {
            if (act == ACT_UP) {
                if (c_cheatSelectedIndex == 0) c_cheatSelectedIndex = -2;
                else c_cheatSelectedIndex = std::max(0, c_cheatSelectedIndex - 1);
            } else if (act == ACT_DOWN && !c_cheatCandidates.empty()) {
                c_cheatSelectedIndex = std::min((int)c_cheatCandidates.size() - 1, c_cheatSelectedIndex + 1);
            } else if (act == ACT_PAGE_UP || act == ACT_LEFT) {
                if (!c_cheatCandidates.empty()) {
                    c_cheatSelectedIndex = std::max(0, c_cheatSelectedIndex - 7);
                }
            } else if (act == ACT_PAGE_DOWN || act == ACT_RIGHT) {
                if (!c_cheatCandidates.empty()) {
                    c_cheatSelectedIndex = std::min((int)c_cheatCandidates.size() - 1, c_cheatSelectedIndex + 7);
                }
            } else if (act == ACT_SELECT) {
                if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
                    open_cheat_calculator(CALC_CTX_EDIT_FIELD, c_cheatCandidates[c_cheatSelectedIndex].value, c_cheatSelectedIndex);
                }
            } else if (act == ACT_BACK) {
                c_menuLevel = MENU_LEVEL_MAIN;
                anim_window_offset_y = 8.0f;
            }
        }
    } else if (c_menuLevel == MENU_LEVEL_RMS_CHEAT) {
        if (c_rmsCheatScanCount == 0) {
            if (act == ACT_UP || act == ACT_DOWN) {
                c_rmsCheatScanMode = (c_rmsCheatScanMode == 0) ? 5 : 0;
            } else if (c_rmsCheatScanMode == 0) {
                if (act == ACT_LEFT) c_rmsCheatTargetValue = std::max(0, c_rmsCheatTargetValue - 1);
                else if (act == ACT_RIGHT) c_rmsCheatTargetValue += 1;
                else if (act == ACT_PAGE_UP) c_rmsCheatTargetValue = std::max(0, c_rmsCheatTargetValue - 100);
                else if (act == ACT_PAGE_DOWN) c_rmsCheatTargetValue += 100;
                else if (act == ACT_ACTION_Y) c_rmsCheatTargetValue = std::max(0, c_rmsCheatTargetValue - 10000);
                else if (act == ACT_ACTION_X) c_rmsCheatTargetValue += 10000;
            }
            if (act == ACT_SELECT) {
                execute_first_rms_scan(c_rmsCheatScanMode, c_rmsCheatTargetValue, 0);
            } else if (act == ACT_BACK) {
                c_menuLevel = MENU_LEVEL_RMS;
                anim_window_offset_y = 8.0f;
            }
        } else if (c_rmsCheatFilterEditing) {
            if (act == ACT_UP) {
                c_rmsCheatScanMode = (c_rmsCheatScanMode - 1 + 5) % 5;
            } else if (act == ACT_DOWN) {
                c_rmsCheatScanMode = (c_rmsCheatScanMode + 1) % 5;
            } else if (c_rmsCheatScanMode == 0) {
                if (act == ACT_LEFT) c_rmsCheatTargetValue = std::max(0, c_rmsCheatTargetValue - 1);
                else if (act == ACT_RIGHT) c_rmsCheatTargetValue += 1;
                else if (act == ACT_PAGE_UP) c_rmsCheatTargetValue = std::max(0, c_rmsCheatTargetValue - 100);
                else if (act == ACT_PAGE_DOWN) c_rmsCheatTargetValue += 100;
                else if (act == ACT_ACTION_Y) c_rmsCheatTargetValue = std::max(0, c_rmsCheatTargetValue - 10000);
                else if (act == ACT_ACTION_X) c_rmsCheatTargetValue += 10000;
            }
            if (act == ACT_SELECT) {
                execute_next_rms_scan(c_rmsCheatScanMode, c_rmsCheatTargetValue);
            } else if (act == ACT_BACK) {
                c_rmsCheatFilterEditing = false;
            }
        } else if (c_rmsCheatSelectedIndex < 0) {
            if (act == ACT_LEFT) c_rmsCheatSelectedIndex = -2;
            else if (act == ACT_RIGHT) c_rmsCheatSelectedIndex = -1;
            else if (act == ACT_DOWN && !c_rmsCheatCandidates.empty()) c_rmsCheatSelectedIndex = 0;
            else if (act == ACT_SELECT) {
                if (c_rmsCheatSelectedIndex == -2) {
                    c_rmsCheatFilterEditing = true;
                } else if (c_rmsCheatSelectedIndex == -1) {
                    reset_rms_cheat_search();
                }
            } else if (act == ACT_BACK) {
                c_menuLevel = MENU_LEVEL_RMS;
                anim_window_offset_y = 8.0f;
            }
        } else {
            if (act == ACT_UP) {
                if (c_rmsCheatSelectedIndex == 0) c_rmsCheatSelectedIndex = -2;
                else c_rmsCheatSelectedIndex = std::max(0, c_rmsCheatSelectedIndex - 1);
            } else if (act == ACT_DOWN && !c_rmsCheatCandidates.empty()) {
                c_rmsCheatSelectedIndex = std::min((int)c_rmsCheatCandidates.size() - 1, c_rmsCheatSelectedIndex + 1);
            } else if (act == ACT_LEFT) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    c_rmsCheatCandidates[c_rmsCheatSelectedIndex].value -= 1;
                }
            } else if (act == ACT_RIGHT) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    c_rmsCheatCandidates[c_rmsCheatSelectedIndex].value += 1;
                }
            } else if (act == ACT_PAGE_UP) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    c_rmsCheatCandidates[c_rmsCheatSelectedIndex].value -= 100;
                }
            } else if (act == ACT_PAGE_DOWN) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    c_rmsCheatCandidates[c_rmsCheatSelectedIndex].value += 100;
                }
            } else if (act == ACT_ACTION_Y) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    c_rmsCheatCandidates[c_rmsCheatSelectedIndex].value -= 10000;
                }
            } else if (act == ACT_ACTION_X) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    c_rmsCheatCandidates[c_rmsCheatSelectedIndex].value += 10000;
                }
            } else if (act == ACT_SELECT) {
                if (!c_rmsCheatCandidates.empty() && c_rmsCheatSelectedIndex >= 0 && c_rmsCheatSelectedIndex < (int)c_rmsCheatCandidates.size()) {
                    apply_rms_cheat_field(c_rmsCheatSelectedIndex);
                }
            } else if (act == ACT_BACK) {
                c_menuLevel = MENU_LEVEL_RMS;
                anim_window_offset_y = 8.0f;
            }
        }
    }
}
