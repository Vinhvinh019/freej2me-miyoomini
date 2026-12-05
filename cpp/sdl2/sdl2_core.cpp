/*
Anbu, an interface between FreeJ2ME emulator and SDL2
Shared Core Engine (sdl2_core)
Modularized and Refactored
*/

#include "sdl2_core.h"
#include "loading_asset.h"
#include "ui_renderer.h"
#include "font8x8.h"
#include "zip_utils.h"
#include "crash_logger.h"
#include "ipc_protocol.h"
#include "gles_renderer.h"
#include "gles2d_batch.h"
#include "shm_framebuffer.h"
#include "virtual_keyboard.h"
#include "cheat_engine.h"
#include "game_browser.h"
#include "system_menu.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <sstream>
#include <pthread.h>
#include <SDL2/SDL.h>
#include <sys/wait.h>
#include <sys/types.h>

static DeviceConfig g_config;

#define M_UP (g_config.key_map.btn_up)
#define M_DOWN (g_config.key_map.btn_down)
#define M_LEFT (g_config.key_map.btn_left)
#define M_RIGHT (g_config.key_map.btn_right)
#define M_A (g_config.key_map.btn_a)
#define M_B (g_config.key_map.btn_b)
#define M_X (g_config.key_map.btn_x)
#define M_Y (g_config.key_map.btn_y)
#define M_start (g_config.key_map.btn_start)
#define M_select (g_config.key_map.btn_select)
#define M_L (g_config.key_map.btn_l1)
#define M_R (g_config.key_map.btn_r1)
#define M_L2 (g_config.key_map.btn_l2)
#define M_R2 (g_config.key_map.btn_r2)
#define M_VolP (g_config.key_map.btn_vol_up)
#define M_VolS (g_config.key_map.btn_vol_down)
#define M_QUIT1 (g_config.key_map.btn_quit1)
#define M_QUIT2 (g_config.key_map.btn_quit2)
#define M_MENU (g_config.key_map.btn_menu)
#define M_L3 (g_config.key_map.btn_l3)
#define M_R3 (g_config.key_map.btn_r3)

#define BYTES 2

int KEY_LEFT = 0;
int KEY_RIGHT = 0;
int KEY_OK = 0;
int KEY_STAR = 0;
int KEY_POUND = 0;
int KEY_1 = 0;
int KEY_3 = 0;
int KEY_7 = 0;
int KEY_9 = 0;
int KEY_0 = 0;

pthread_t t_capturing;

int angle = 0;
int source_width = 0, source_height = 0;
int display_width = 640, display_height = 480;

unsigned int last_time = 0;
bool capturing = true;
int rotate = 0;
int overlay_scale = 2;

SDL_Renderer *mRenderer = nullptr;
SDL_Texture *mTexture = nullptr;
SDL_Window *mWindow = nullptr;
SDL_Joystick *g_joystick = nullptr;

// OpenGL ES 3.2 hardware renderer, 2D GPU Batcher, & POSIX Shared Memory framebuffers
GlesRenderer g_gles;
Gles2dBatchRenderer g_gles2d;
ShmFramebuffer g_shm;
ShmFramebuffer g_cmd_shm;
bool g_use_gles = false;
int g_last_gles_scale_quality = -1;
bool g_last_frame_is_shm = false;
bool g_last_frame_is_cmd2d = false;
int g_last_shm_slot = 0;
int g_raw_frame_w = 0;
int g_raw_frame_h = 0;
int g_gpu_rotation = 0;

// Crosshair / Pointer state
float cursor_x = 0.0f;
float cursor_y = 0.0f;
bool crosshair_visible = false;
bool touch_pressed = false;
uint32_t last_crosshair_activity_time = 0;
float rjoy_axis_x = 0.0f;
float rjoy_axis_y = 0.0f;
bool use_mouse = false;
SDL_Rect g_dest = { 0, 0, 640, 480 };

#define KEYHOLD_TIMER_FIRST   12
#define KEYHOLD_TIMER         3
#define REPEAT_INTERVAL 200
#define SDL_JOYSTICK_BUTTON_MAX 50 

typedef struct {  
    bool isPressed;  
    uint32_t m_timer; 
} JoyButtonState;  
  
JoyButtonState joyButtons[SDL_JOYSTICK_BUTTON_MAX];  
  
void initButtonStates() {  
    for (int i = 0; i < SDL_JOYSTICK_BUTTON_MAX; ++i) {  
        joyButtons[i].isPressed = false;  
        joyButtons[i].m_timer = 0;
    }  
}

uint32_t m_timer = 0;
uint32_t j_btn = 0;

bool hotkey_pressed = false;
Uint32 hotkey_press_time = 0;
bool hotkey_triggered_menu = false;
float anim_window_offset_y = 0.0f;
float anim_vk_shift_y = 0.0f;
Uint32 last_anim_ticks = 0;

pthread_mutex_t g_ui_mutex = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;

uint32_t btn2keycode(uint32_t btn)
{
	if (btn == (uint32_t)M_UP) return SDLK_UP;
	if (btn == (uint32_t)M_DOWN) return SDLK_DOWN;
	if (btn == (uint32_t)M_LEFT) return SDLK_LEFT;
	if (btn == (uint32_t)M_RIGHT) return SDLK_RIGHT;
	return 0;
}

void tick()
{
	if (j_btn >= (uint32_t)M_UP && j_btn <= (uint32_t)M_RIGHT)
	{
		if (joyButtons[j_btn].isPressed)
		{
			if (m_timer)
			{
				--m_timer;
				if (!m_timer)
				{
					m_timer = KEYHOLD_TIMER;
					SDL_Event event;
					event.type = SDL_KEYDOWN;
					event.key.keysym.sym = btn2keycode(j_btn);
					event.key.state = SDL_PRESSED;
					SDL_PushEvent(&event);
				}
			}
			else
			{
				m_timer = KEYHOLD_TIMER_FIRST;
			}
		}
		else
		{
			if (m_timer) m_timer = 0;
		}
	}
}

void draw_fps_crosshair(SDL_Renderer* renderer, const SDL_Rect* dest)
{
	if (!crosshair_visible || !dest || dest->w <= 0 || dest->h <= 0 || source_width <= 0 || source_height <= 0) {
		return;
	}

	int screen_cx = dest->x + (int)((cursor_x + 0.5f) * dest->w / source_width);
	int screen_cy = dest->y + (int)((cursor_y + 0.5f) * dest->h / source_height);

	int gap = 4;
	int len = 7;

	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 220);
	SDL_Rect h_bar_left_bg = { screen_cx - gap - len - 1, screen_cy - 1, len + 2, 3 };
	SDL_Rect h_bar_right_bg = { screen_cx + gap - 1, screen_cy - 1, len + 2, 3 };
	SDL_RenderFillRect(renderer, &h_bar_left_bg);
	SDL_RenderFillRect(renderer, &h_bar_right_bg);

	SDL_Rect v_bar_top_bg = { screen_cx - 1, screen_cy - gap - len - 1, 3, len + 2 };
	SDL_Rect v_bar_bottom_bg = { screen_cx - 1, screen_cy + gap - 1, 3, len + 2 };
	SDL_RenderFillRect(renderer, &v_bar_top_bg);
	SDL_RenderFillRect(renderer, &v_bar_bottom_bg);

	SDL_Rect dot_bg = { screen_cx - 1, screen_cy - 1, 3, 3 };
	SDL_RenderFillRect(renderer, &dot_bg);

	if (touch_pressed) {
		SDL_SetRenderDrawColor(renderer, 50, 255, 50, 255);
	} else {
		SDL_SetRenderDrawColor(renderer, 255, 50, 50, 255);
	}

	SDL_Rect h_bar_left = { screen_cx - gap - len, screen_cy, len, 1 };
	SDL_Rect h_bar_right = { screen_cx + gap, screen_cy, len, 1 };
	SDL_RenderFillRect(renderer, &h_bar_left);
	SDL_RenderFillRect(renderer, &h_bar_right);

	SDL_Rect v_bar_top = { screen_cx, screen_cy - gap - len, 1, len };
	SDL_Rect v_bar_bottom = { screen_cx, screen_cy + gap, 1, len };
	SDL_RenderFillRect(renderer, &v_bar_top);
	SDL_RenderFillRect(renderer, &v_bar_bottom);

	SDL_RenderDrawPoint(renderer, screen_cx, screen_cy);
}

static uint32_t last_crosshair_tick = 0;
static bool rjoy_key_up = false;
static bool rjoy_key_down = false;
static bool rjoy_key_left = false;
static bool rjoy_key_right = false;

static void release_rjoy_keys()
{
	if (rjoy_key_up)    { rjoy_key_up = false;    sendKey(SDLK_i, false); }
	if (rjoy_key_down)  { rjoy_key_down = false;  sendKey(SDLK_k, false); }
	if (rjoy_key_left)  { rjoy_key_left = false;  sendKey(SDLK_j, false); }
	if (rjoy_key_right) { rjoy_key_right = false; sendKey(SDLK_l, false); }
}

void update_crosshair()
{
	uint32_t now = SDL_GetTicks();
	float dt = (last_crosshair_tick == 0) ? 0.016f : (now - last_crosshair_tick) / 1000.0f;
	if (dt > 0.1f) dt = 0.1f;
	last_crosshair_tick = now;

	if (!use_mouse) {
		if (crosshair_visible && !touch_pressed && (now - last_crosshair_activity_time > 5000)) {
			crosshair_visible = false;
		}
		return;
	}

	crosshair_visible = true;
	float deadzone = 4000.0f;
	float rx = 0.0f;
	float ry = 0.0f;

	if (fabs(rjoy_axis_x) > deadzone) {
		float sign = (rjoy_axis_x > 0) ? 1.0f : -1.0f;
		float norm = (fabs(rjoy_axis_x) - deadzone) / (32767.0f - deadzone);
		rx = sign * (norm * norm * 0.7f + norm * 0.3f);
	}
	if (fabs(rjoy_axis_y) > deadzone) {
		float sign = (rjoy_axis_y > 0) ? 1.0f : -1.0f;
		float norm = (fabs(rjoy_axis_y) - deadzone) / (32767.0f - deadzone);
		ry = sign * (norm * norm * 0.7f + norm * 0.3f);
	}

	if (rx != 0.0f || ry != 0.0f) {
		last_crosshair_activity_time = now;

		float base_speed = (float)std::max(source_width, source_height) * 1.5f;
		if (base_speed < 300.0f) base_speed = 360.0f;

		cursor_x += rx * base_speed * dt;
		cursor_y += ry * base_speed * dt;

		if (cursor_x < 0.0f) cursor_x = 0.0f;
		if (cursor_y < 0.0f) cursor_y = 0.0f;
		if (source_width > 0 && cursor_x >= (float)source_width) cursor_x = (float)(source_width - 1);
		if (source_height > 0 && cursor_y >= (float)source_height) cursor_y = (float)(source_height - 1);

		if (touch_pressed) {
			sendTouchEvent((int)cursor_x, (int)cursor_y, true);
		}
	}
}

void check_screenshot_trigger(SDL_Renderer* renderer) {
	if (access("/tmp/freej2me_cmd_trigger", F_OK) == 0) {
		FILE* f = fopen("/tmp/freej2me_cmd_trigger", "r");
		if (f) {
			char cmd[64] = {0};
			if (fscanf(f, "%63s", cmd) == 1) {
				if (strcmp(cmd, "menu_main") == 0) {
					open_menu();
					c_menuLevel = MENU_LEVEL_MAIN;
					c_menuSelectedIndex = 1;
				} else if (strcmp(cmd, "menu_settings") == 0 || strcmp(cmd, "menu_display") == 0 || strcmp(cmd, "menu_controls") == 0) {
					open_menu();
					c_menuLevel = MENU_LEVEL_SETTINGS;
					c_submenuSettingsIndex = (strcmp(cmd, "menu_controls") == 0) ? 4 : 0;
					anim_settings_scroll = 0.0f;
				} else if (strcmp(cmd, "menu_cheat") == 0) {
					open_menu();
					load_cheat_fields();
					c_menuLevel = MENU_LEVEL_CHEAT;
					anim_window_offset_y = -8.0f;
				} else if (strncmp(cmd, "cheat_first_scan_", 17) == 0) {
					int val = atoi(cmd + 17);
					execute_first_scan(val);
				} else if (strncmp(cmd, "cheat_next_scan_", 16) == 0) {
					int val = atoi(cmd + 16);
					execute_next_scan(val);
				} else if (strcmp(cmd, "cheat_reset") == 0) {
					reset_cheat_search();
				} else if (strncmp(cmd, "cheat_filter_edit_", 18) == 0) {
					int val = atoi(cmd + 18);
					c_cheatFilterEditing = true;
					c_cheatTargetValue = val;
				} else if (strcmp(cmd, "cheat_inc") == 0) {
					if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
						c_cheatCandidates[c_cheatSelectedIndex].value += 100;
					}
				} else if (strcmp(cmd, "cheat_apply") == 0) {
					if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
						apply_cheat_field(c_cheatSelectedIndex);
					}
				} else if (strcmp(cmd, "menu_new_games") == 0) {
					open_menu();
					new_game_menu_active = true;
					c_rootPath = "/mnt/union/ROMS/J2ME/Viet Hoa";
					scan_new_games(renderer);
				} else if (strcmp(cmd, "menu_close") == 0) {
					cancel_and_close_menu();
				} else if (strncmp(cmd, "launch_game_", 12) == 0) {
					int idx = atoi(cmd + 12);
					sendCommandToJava(0x0C, idx);
				} else if (strncmp(cmd, "switch_session_", 15) == 0) {
					int idx = atoi(cmd + 15);
					sendCommandToJava(0x08, idx);
				} else if (strcmp(cmd, "enable_bg") == 0) {
					c_runInBackground = true;
					sendCommandToJava(0x07, 1);
				} else if (strcmp(cmd, "toggle_dpad_mode") == 0) {
					c_dpadMode = 1 - c_dpadMode;
					int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
					if (currentTarget >= 0 && currentTarget < (int)c_sessionDpadModes.size()) {
						c_sessionDpadModes[currentTarget] = c_dpadMode;
					}
				} else if (strcmp(cmd, "toggle_ok_mode") == 0) {
					c_okKeyMode = 1 - c_okKeyMode;
					int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
					if (currentTarget >= 0 && currentTarget < (int)c_sessionOkKeyModes.size()) {
						c_sessionOkKeyModes[currentTarget] = c_okKeyMode;
					}
				} else if (strcmp(cmd, "apply_menu") == 0) {
					apply_and_close_menu();
				}
			}
			fclose(f);
		}
		remove("/tmp/freej2me_cmd_trigger");

		if (menu_active) {
			if (g_use_gles) {
				g_gles.clearUiOverlay(0, 0, 0, 255);
				if (new_game_menu_active) {
					draw_new_game_menu_ui(renderer);
				} else {
					draw_menu_ui(renderer);
				}
				g_gles.present(false, nullptr, 0, true);
			} else {
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
				SDL_RenderClear(renderer);
				if (new_game_menu_active) {
					draw_new_game_menu_ui(renderer);
				} else {
					draw_menu_ui(renderer);
				}
				SDL_RenderPresent(renderer);
			}
		}
	}

	if (access("/tmp/freej2me_screenshot_trigger", F_OK) == 0) {
		if (menu_active) {
			if (g_use_gles) {
				g_gles.clearUiOverlay(0, 0, 0, 255);
				if (new_game_menu_active) {
					draw_new_game_menu_ui(renderer);
				} else {
					draw_menu_ui(renderer);
				}
				g_gles.present(false, nullptr, 0, true);
			} else {
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
				SDL_RenderClear(renderer);
				if (new_game_menu_active) {
					draw_new_game_menu_ui(renderer);
				} else {
					draw_menu_ui(renderer);
				}
				SDL_RenderPresent(renderer);
			}
		}

		int w = display_width > 0 ? display_width : 640;
		int h = display_height > 0 ? display_height : 480;
		SDL_Surface* sshot = g_use_gles
			? g_gles.captureScreenshot()
			: SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
		if (sshot) {
			if (!g_use_gles) {
				SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, sshot->pixels, sshot->pitch);
			}
			SDL_SaveBMP(sshot, "/tmp/freej2me_screenshot.bmp");
			SDL_FreeSurface(sshot);
			printf("[SCREENSHOT] Saved /tmp/freej2me_screenshot.bmp (%dx%d, menu_active=%d, gles=%d)\n", w, h, menu_active ? 1 : 0, g_use_gles ? 1 : 0);
			fflush(stdout);
		}
		remove("/tmp/freej2me_screenshot_trigger");
	}
}

void drawFrame(unsigned char *frame, SDL_Texture *mTexture, size_t pitch, SDL_Rect *dest, int interFrame = 16)
{
	last_time = SDL_GetTicks();

	float target_shift = (vk_active && !vk_is_form_textbox) ? ((display_height > 0 ? display_height : 480) / 4.0f) : 0.0f;
	anim_vk_shift_y += (target_shift - anim_vk_shift_y) * 0.35f;
	if (fabs(target_shift - anim_vk_shift_y) < 0.5f) {
		anim_vk_shift_y = target_shift;
	}

	SDL_Rect actual_dest = dest ? *dest : SDL_Rect{0, 0, display_width, display_height};
	actual_dest.y -= (int)anim_vk_shift_y;

	if (g_use_gles) {
		if (c_scaleQuality != g_last_gles_scale_quality) {
			g_gles.setScaleQuality(c_scaleQuality);
			g_last_gles_scale_quality = c_scaleQuality;
		}

		if (g_last_frame_is_cmd2d) {
			// External FBO texture already rendered by g_gles2d.executeCommandBuffer()
		} else if (g_last_frame_is_shm && g_shm.valid() && g_raw_frame_w > 0 && g_raw_frame_h > 0) {
			const uint8_t* shm_ptr = g_shm.slot_ptr(g_last_shm_slot);
			if (shm_ptr) {
				g_gles.uploadGameFrame(shm_ptr, g_raw_frame_w, g_raw_frame_h, FramePixelFormat::ARGB8888_LE);
			}
		} else if (frame != nullptr && source_width > 0 && source_height > 0) {
			g_gles.uploadGameFrame(frame, source_width, source_height, FramePixelFormat::RGB565);
		}

		bool has_overlay = (vk_active || anim_vk_shift_y > 0.5f || crosshair_visible);
		if (has_overlay) {
			g_gles.clearUiOverlay(0, 0, 0, 0);
			if (vk_active || anim_vk_shift_y > 0.5f) {
				int vw = display_width > 0 ? display_width : 640;
				int vh = display_height > 0 ? display_height : 480;
				draw_keyboard(mRenderer, 0, 0, vw, vh);
			}
			draw_fps_crosshair(mRenderer, &actual_dest);
		}

		g_gles.present(true, &actual_dest, g_last_frame_is_shm ? g_gpu_rotation : 0, has_overlay);
		check_screenshot_trigger(mRenderer);
		return;
	}

	SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
	SDL_RenderClear(mRenderer);
	if (frame != nullptr && mTexture != nullptr) {
		SDL_UpdateTexture(mTexture, NULL, frame, pitch);
		SDL_RenderCopy(mRenderer, mTexture, NULL, &actual_dest);
	}

	if (vk_active || anim_vk_shift_y > 0.5f) {
		int vx = 0;
		int vy = 0;
		int vw = display_width > 0 ? display_width : 640;
		int vh = display_height > 0 ? display_height : 480;
		draw_keyboard(mRenderer, vx, vy, vw, vh);
	}

	draw_fps_crosshair(mRenderer, &actual_dest);

	SDL_RenderPresent(mRenderer);
	check_screenshot_trigger(mRenderer);
}

void show_loading_screen(SDL_Renderer* renderer)
{
	SDL_Surface* bmp = nullptr;
	if (g_loading_bmp_size > 0 && g_loading_bmp_data != nullptr) {
		SDL_RWops* rw = SDL_RWFromConstMem(g_loading_bmp_data, g_loading_bmp_size);
		if (rw) {
			bmp = SDL_LoadBMP_RW(rw, 1);
		}
	}

	if (!bmp) {
		const char* candidate_paths[] = {
			"loading.bmp",
			"./loading.bmp",
			"cpp/sdl2/loading.bmp",
			"/opt/muos/share/emulator/freej2me/loading.bmp",
			"/mnt/mmc/MUOS/emulator/freej2me/loading.bmp",
			"/mnt/SDCARD/App/freej2me/loading.bmp"
		};
		for (const char* path : candidate_paths) {
			bmp = SDL_LoadBMP(path);
			if (bmp) break;
		}
	}

	if (bmp) {
		SDL_Texture* loading_tex = SDL_CreateTextureFromSurface(renderer, bmp);
		SDL_FreeSurface(bmp);
		if (loading_tex) {
			if (g_use_gles) {
				g_gles.clearUiOverlay(0, 0, 0, 255);
				SDL_RenderCopy(renderer, loading_tex, NULL, NULL);
				g_gles.present(false, nullptr, 0, true);
			} else {
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
				SDL_RenderClear(renderer);
				SDL_RenderCopy(renderer, loading_tex, NULL, NULL);
				SDL_RenderPresent(renderer);
			}
			SDL_DestroyTexture(loading_tex);
			return;
		}
	}

	if (g_use_gles) {
		g_gles.clearUiOverlay(0, 0, 0, 255);
		g_gles.present(false, nullptr, 0, true);
	} else {
		SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
		SDL_RenderClear(renderer);
		SDL_RenderPresent(renderer);
	}
}

void init(int scale_quality = 0)
{
	vk_active = false;
	FILE* fk = fopen("/tmp/freej2me_kb", "w");
	if (fk) {
		fprintf(fk, "0");
		fclose(fk);
	}

	if (source_width == 0 || source_height == 0)
	{
		std::string err = "anbu: Neither width nor height parameters can be 0 (got " + std::to_string(source_width) + "x" + std::to_string(source_height) + ").";
		std::cout << err << std::endl;
		log_sdl_crash("Invalid Dimensions", err.c_str());
		exit(0);
	}

	cursor_x = source_width / 2.0f;
	cursor_y = source_height / 2.0f;

	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) 
	{
		std::string err = std::string("SDL initialization failed: ") + SDL_GetError();
		std::cout << err << std::endl;
		log_sdl_crash("SDL_Init Failed", err.c_str());
		exit(0);
	}
	
	if (SDL_NumJoysticks() > 0)
	{
		g_joystick = SDL_JoystickOpen(0);
		if (g_joystick)
		{
			std::cout << "Opened Joystick: " << SDL_JoystickName(g_joystick) << std::endl;
		}
	}
	initButtonStates();

	display_width = g_config.screen_width;
	display_height = g_config.screen_height;
	rotate = g_config.default_rotation;

	const char* no_gles_env = getenv("FREEJ2ME_NO_GLES");
	bool try_gles = !(no_gles_env && strcmp(no_gles_env, "1") == 0);

	if (try_gles) {
		mWindow = SDL_CreateWindow("FreeJ2ME", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, display_width, display_height, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
		if (mWindow != NULL && g_gles.init(mWindow, display_width, display_height)) {
			g_use_gles = true;
			mRenderer = g_gles.uiRenderer();
			g_gles.setScaleQuality(scale_quality);
			g_last_gles_scale_quality = scale_quality;
		} else {
			if (mWindow != NULL) {
				SDL_DestroyWindow(mWindow);
				mWindow = NULL;
			}
			g_use_gles = false;
			printf("[GLES] Falling back to legacy SDL_Renderer.\n");
			fflush(stdout);
		}
	}

	if (!g_use_gles) {
		mWindow = SDL_CreateWindow("FreeJ2ME", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, display_width, display_height, SDL_WINDOW_SHOWN);
		if (mWindow == NULL)
		{
			std::string err = std::string("Could not create window: ") + SDL_GetError();
			std::cout << err << std::endl;
			log_sdl_crash("SDL_CreateWindow Failed", err.c_str());
			exit(0);
		}
		
		mRenderer = SDL_CreateRenderer(mWindow, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
		if (mRenderer == NULL)
		{
			std::string err = std::string("Could not create renderer: ") + SDL_GetError();
			std::cout << err << std::endl;
			log_sdl_crash("SDL_CreateRenderer Failed", err.c_str());
			exit(0);
		}

		if (scale_quality == 1) {
			SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
		} else {
			SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
		}
		SDL_RenderSetLogicalSize(mRenderer, display_width, display_height);
	}
	
	show_loading_screen(mRenderer);
}

extern void hw_boost_tick(bool in_menu);

void startStreaming()
{
	size_t pitch = source_width * sizeof(char) * BYTES;
	SDL_Rect dest = getDestinationRect(source_width, source_height);
	if (!g_use_gles) {
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
		mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
	}
	
	size_t num_chars = source_width * source_height * BYTES;
	unsigned char* frame = new unsigned char[num_chars];
	unsigned char header[8];
	bool menu_was_active = false;
	
	while (capturing)
	{
		hw_boost_tick(menu_active);
		vk_poll_state();

		if (hotkey_pressed && !hotkey_triggered_menu) {
			if (SDL_GetTicks() - hotkey_press_time >= 500) {
				if (menu_active) {
					cancel_and_close_menu();
				} else {
					open_menu();
				}
				hotkey_triggered_menu = true;
			}
		}

		if (menu_active) {
			Uint32 current_ticks = SDL_GetTicks();
			float dt = (last_anim_ticks == 0) ? 0.016f : (float)(current_ticks - last_anim_ticks) / 1000.0f;
			if (dt > 0.05f) dt = 0.05f;
			last_anim_ticks = current_ticks;

			float prev_win_y = anim_window_offset_y;
			float prev_sw_x = anim_switcher_x;
			float prev_menu_y = anim_menu_y;
			float prev_menu_a = anim_menu_alpha;
			float prev_set_s = anim_settings_scroll;
			float prev_rms_y = anim_rms_y;
			float prev_rms_s = anim_rms_list_scroll;
			float prev_cheat_s = anim_cheat_scroll;
			float prev_grid_c = anim_grid_col;
			float prev_grid_r = anim_grid_row;
			float prev_grid_s = anim_grid_scroll;

			anim_window_offset_y = ui_lerp(anim_window_offset_y, 0.0f, 22.0f, dt);
			anim_switcher_x = ui_lerp(anim_switcher_x, (float)c_switcherIndex, 20.0f, dt);

			anim_main_menu_scroll = 0.0f;
			float target_menu_y = (c_menuSelectedIndex >= 1) ? (178.0f + (c_menuSelectedIndex - 1) * 38.0f) : 178.0f;
			float target_menu_alpha = (c_menuSelectedIndex >= 1) ? 1.0f : 0.0f;
			anim_menu_y = ui_lerp(anim_menu_y, target_menu_y, 28.0f, dt);
			anim_menu_alpha = ui_lerp(anim_menu_alpha, target_menu_alpha, 28.0f, dt);

			float item_center = get_settings_raw_y(c_submenuSettingsIndex) + 17.0f;
			float target_settings_scroll = item_center - 180.0f;
			if (target_settings_scroll < 0.0f) target_settings_scroll = 0.0f;
			if (target_settings_scroll > 140.0f) target_settings_scroll = 140.0f;
			anim_settings_scroll = ui_lerp(anim_settings_scroll, target_settings_scroll, 18.0f, dt);

			float target_rms_y = 74.0f + c_submenuRmsIndex * 56.0f;
			anim_rms_y = ui_lerp(anim_rms_y, target_rms_y, 25.0f, dt);

			float target_rms_scroll = (selected_rms_file_idx >= 6) ? (float)(selected_rms_file_idx - 5) : 0.0f;
			anim_rms_list_scroll = ui_lerp(anim_rms_list_scroll, target_rms_scroll, 18.0f, dt);

			float target_cheat_scroll = (c_cheatSelectedIndex >= 6) ? (float)(c_cheatSelectedIndex - 5) : 0.0f;
			anim_cheat_scroll = ui_lerp(anim_cheat_scroll, target_cheat_scroll, 18.0f, dt);

			int num_cols = 6;
			int sel_col = (new_game_files.size() > 0) ? (selected_new_game_idx % num_cols) : 0;
			int sel_row = (new_game_files.size() > 0) ? (selected_new_game_idx / num_cols) : 0;
			float target_scroll = (sel_row >= 3) ? (float)(sel_row - 2) : 0.0f;
			anim_grid_col = ui_lerp(anim_grid_col, (float)sel_col, 25.0f, dt);
			anim_grid_row = ui_lerp(anim_grid_row, (float)sel_row, 25.0f, dt);
			anim_grid_scroll = ui_lerp(anim_grid_scroll, target_scroll, 18.0f, dt);

			static Uint32 last_drawn_input_time = 0;
			static int last_drawn_level = -1;
			static int last_drawn_confirm = -1;
			bool anim_moving = (prev_win_y != anim_window_offset_y || prev_sw_x != anim_switcher_x ||
			                    prev_menu_y != anim_menu_y || prev_menu_a != anim_menu_alpha ||
			                    prev_set_s != anim_settings_scroll || prev_rms_y != anim_rms_y ||
			                    prev_rms_s != anim_rms_list_scroll || prev_cheat_s != anim_cheat_scroll ||
			                    prev_grid_c != anim_grid_col || prev_grid_r != anim_grid_row ||
			                    prev_grid_s != anim_grid_scroll);
			bool shader_changed = (c_scaleQuality != g_last_gles_scale_quality);
			bool need_redraw = (!menu_was_active || anim_moving || shader_changed || new_game_menu_active ||
			                    last_drawn_input_time != last_menu_input_time ||
			                    last_drawn_level != (int)c_menuLevel ||
			                    last_drawn_confirm != (int)confirm_dialog_type);

			if (need_redraw) {
				Uint32 frame_start = SDL_GetTicks();
				last_drawn_input_time = last_menu_input_time;
				last_drawn_level = (int)c_menuLevel;
				last_drawn_confirm = (int)confirm_dialog_type;

				pthread_mutex_lock(&g_ui_mutex);
				if (g_use_gles) {
					if (shader_changed) {
						g_gles.setScaleQuality(c_scaleQuality);
						g_last_gles_scale_quality = c_scaleQuality;
					}
					// Translucent glass backdrop over live paused game frame
					g_gles.clearUiOverlay(0, 0, 0, 0);
					if (new_game_menu_active) {
						draw_new_game_menu_ui(mRenderer);
					} else {
						draw_menu_ui(mRenderer);
					}
					g_gles.present(true, &dest, g_last_frame_is_shm ? g_gpu_rotation : 0, true);
				} else {
					SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
					SDL_RenderClear(mRenderer);
					if (new_game_menu_active) {
						draw_new_game_menu_ui(mRenderer);
					} else {
						draw_menu_ui(mRenderer);
					}
					SDL_RenderPresent(mRenderer);
				}
				check_screenshot_trigger(mRenderer);
				pthread_mutex_unlock(&g_ui_mutex);

				// True 60 FPS pacing (16ms budget minus actual draw time)
				Uint32 elapsed = SDL_GetTicks() - frame_start;
				if (elapsed < 16) {
					SDL_Delay(16 - elapsed);
				}
			} else {
				// Idle menu: skip redundant software redraw & GPU texture upload
				check_screenshot_trigger(mRenderer);
				SDL_Delay(16);
			}
			menu_was_active = true;
			continue;
		}

		if (menu_was_active) {
			menu_was_active = false;
			if (g_use_gles) {
				drawFrame(g_last_frame_is_shm ? nullptr : frame, mTexture, pitch, &dest);
			} else if (frame != nullptr && mTexture != nullptr) {
				drawFrame(frame, mTexture, pitch, &dest);
			}
		}

		update_crosshair();

		int header_state = readFrameHeaderSync(header, 16);
		if (header_state == 0) {
			if ((crosshair_visible || vk_active || anim_vk_shift_y > 0.5f) && (g_last_frame_is_shm || frame != nullptr)) {
				drawFrame(g_last_frame_is_shm ? nullptr : frame, mTexture, pitch, &dest);
			}
			continue;
		}
		if (header_state == -1) {
			if (!sendQuitEvent()) {
				break;
			}
		}

		// Fast path 3B: 0x55 0xAC = Shared Memory 2D GPU Command Buffer frame
		if (header[0] == 0x55 && header[1] == (unsigned char)0xAC) {
			int raw_w = (header[2] << 8) | header[3];
			int raw_h = (header[4] << 8) | header[5];
			int new_rot = header[6] & 3;
			int slot = header[7] & 1;
			int eff_w = (new_rot == 1 || new_rot == 3) ? raw_h : raw_w;
			int eff_h = (new_rot == 1 || new_rot == 3) ? raw_w : raw_h;

			if (eff_w > 0 && eff_h > 0 && (eff_w != source_width || eff_h != source_height || new_rot != rotate)) {
				source_width = eff_w;
				source_height = eff_h;
				rotate = new_rot;
				if (!menu_active) {
					c_rotation = new_rot;
					read_freej2me_state();
					for (int r = 0; r < NUM_RESOLUTION_PRESETS; r++) {
						if (RESOLUTION_PRESETS[r].w == eff_w && RESOLUTION_PRESETS[r].h == eff_h) {
							c_resolutionIndex = r;
							break;
						}
					}
				}
				dest = getDestinationRect(source_width, source_height);
			}

			if (g_use_gles && g_cmd_shm.valid() && raw_w > 0 && raw_h > 0) {
				const uint8_t* slot_ptr = g_cmd_shm.slot_ptr(slot);
				if (slot_ptr) {
					uint32_t cmd_bytes = 0;
					memcpy(&cmd_bytes, slot_ptr, 4);
					if (cmd_bytes > 0 && cmd_bytes <= ShmFramebuffer::SHM_SLOT_BYTES - 4) {
						if (g_gles2d.executeCommandBuffer(slot_ptr + 4, cmd_bytes, raw_w, raw_h)) {
							g_gles.setExternalGameTexture(g_gles2d.fboTexture(), raw_w, raw_h);
							g_last_frame_is_cmd2d = true;
							g_last_frame_is_shm = true;
							g_raw_frame_w = raw_w;
							g_raw_frame_h = raw_h;
							g_gpu_rotation = new_rot;
							update_crosshair();
							drawFrame(nullptr, mTexture, pitch, &dest);
						}
					}
				}
			}
			continue;
		}

		// Fast path: 0x55 0xAB = Shared Memory ARGB8888 frame (zero pipe payload, GPU rotation)
		if (header[0] == 0x55 && header[1] == (unsigned char)0xAB) {
			g_last_frame_is_cmd2d = false;
			int raw_w = (header[2] << 8) | header[3];
			int raw_h = (header[4] << 8) | header[5];
			int new_rot = header[6] & 3;
			int slot = header[7] & 1;
			int eff_w = (new_rot == 1 || new_rot == 3) ? raw_h : raw_w;
			int eff_h = (new_rot == 1 || new_rot == 3) ? raw_w : raw_h;

			if (eff_w > 0 && eff_h > 0 && (eff_w != source_width || eff_h != source_height || new_rot != rotate)) {
				source_width = eff_w;
				source_height = eff_h;
				rotate = new_rot;
				if (!menu_active) {
					c_rotation = new_rot;
					read_freej2me_state();
					for (int r = 0; r < NUM_RESOLUTION_PRESETS; r++) {
						if (RESOLUTION_PRESETS[r].w == eff_w && RESOLUTION_PRESETS[r].h == eff_h) {
							c_resolutionIndex = r;
							break;
						}
					}
					int target_sess = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionPresetScaleQualities.size()) ? c_sessionIndex : 0;
					if (!c_sessionPresetScaleQualities.empty() && target_sess < (int)c_sessionPresetScaleQualities.size()) {
						if (c_resolutionIndex >= 0 && c_resolutionIndex < (int)c_sessionPresetScaleQualities[target_sess].size()) {
							c_scaleQuality = c_sessionPresetScaleQualities[target_sess][c_resolutionIndex];
						}
					}
				}
				dest = getDestinationRect(source_width, source_height);
			}

			g_last_frame_is_shm = true;
			g_last_shm_slot = slot;
			g_raw_frame_w = raw_w;
			g_raw_frame_h = raw_h;
			g_gpu_rotation = new_rot;

			update_crosshair();
			drawFrame(nullptr, mTexture, pitch, &dest);
			continue;
		}

		// Legacy path: 0x55 0xAA = RGB565 frame over stdin pipe
		if (header[0] == 0x55 && header[1] == (unsigned char)0xAA) {
			g_last_frame_is_cmd2d = false;
			g_last_frame_is_shm = false;
			g_gpu_rotation = 0;
			int new_w = (header[2] << 8) | header[3];
			int new_h = (header[4] << 8) | header[5];
			int new_rot = header[6];

			if (new_w > 0 && new_h > 0 && (new_w != source_width || new_h != source_height || new_rot != rotate)) {
				source_width = new_w;
				source_height = new_h;
				rotate = new_rot;
				if (!menu_active) {
					c_rotation = new_rot;
					read_freej2me_state();
					for (int r = 0; r < NUM_RESOLUTION_PRESETS; r++) {
						if (RESOLUTION_PRESETS[r].w == new_w && RESOLUTION_PRESETS[r].h == new_h) {
							c_resolutionIndex = r;
							break;
						}
					}
					int target_sess = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionPresetScaleQualities.size()) ? c_sessionIndex : 0;
					if (!c_sessionPresetScaleQualities.empty() && target_sess < (int)c_sessionPresetScaleQualities.size()) {
						if (c_resolutionIndex >= 0 && c_resolutionIndex < (int)c_sessionPresetScaleQualities[target_sess].size()) {
							c_scaleQuality = c_sessionPresetScaleQualities[target_sess][c_resolutionIndex];
						}
					}
				}
				if (!g_use_gles) {
					SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
					if (mTexture) SDL_DestroyTexture(mTexture);
					mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
					SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
					SDL_RenderClear(mRenderer);
				}
				pitch = source_width * sizeof(char) * BYTES;
				dest = getDestinationRect(source_width, source_height);

				delete[] frame;
				num_chars = source_width * source_height * BYTES;
				frame = new unsigned char[num_chars];
			}
		}

		int frame_state = readExactTimeout(frame, num_chars, 50);
		if (frame_state == -1) {
			if (!sendQuitEvent()) {
				break;
			}
		}
		if (frame_state == 1) {
			update_crosshair();
			drawFrame(frame, mTexture, pitch, &dest);
		}
	}

	if (g_joystick)
	{
		SDL_JoystickClose(g_joystick);
	}
	if (mTexture) {
		SDL_DestroyTexture(mTexture);
		mTexture = nullptr;
	}
	if (g_use_gles) {
		g_gles2d.shutdown();
		g_gles.shutdown();
		mRenderer = nullptr;
	} else if (mRenderer) {
		SDL_DestroyRenderer(mRenderer);
		mRenderer = nullptr;
	}
	if (mWindow) {
		SDL_DestroyWindow(mWindow);
		mWindow = nullptr;
	}
	delete[] frame;
}

void updateMouse(int direct)
{
	crosshair_visible = true;
	last_crosshair_activity_time = SDL_GetTicks();
	switch (direct)
	{
		case SDLK_UP:
			cursor_y -= 6.0f;
			if (cursor_y < 0.0f) cursor_y = 0.0f;
			break;
		case SDLK_DOWN:
			cursor_y += 6.0f;
			if (source_height > 0 && cursor_y >= (float)source_height) cursor_y = (float)(source_height - 1);
			break;
		case SDLK_LEFT:
			cursor_x -= 6.0f;
			if (cursor_x < 0.0f) cursor_x = 0.0f;
			break;
		case SDLK_RIGHT:
			cursor_x += 6.0f;
			if (source_width > 0 && cursor_x >= (float)source_width) cursor_x = (float)(source_width - 1);
			break;
	}
	if (touch_pressed) {
		sendTouchEvent((int)cursor_x, (int)cursor_y, true);
	}
}

static inline MenuAction map_input_to_menu_action(int key) {
	if (key == M_UP || key == SDLK_UP) return ACT_UP;
	if (key == M_DOWN || key == SDLK_DOWN) return ACT_DOWN;
	if (key == M_LEFT || key == SDLK_LEFT) return ACT_LEFT;
	if (key == M_RIGHT || key == SDLK_RIGHT) return ACT_RIGHT;
	if (key == M_A || key == SDLK_RETURN || key == SDLK_KP_ENTER) return ACT_SELECT;
	if (key == M_B || key == SDLK_ESCAPE || key == M_QUIT1 || key == M_QUIT2 || key == M_MENU || key == SDLK_HOME) return ACT_BACK;
	if (key == M_start || key == SDLK_SPACE) return ACT_APPLY;
	if (key == M_X || key == SDLK_x) return ACT_ACTION_X;
	if (key == M_Y || key == SDLK_y) return ACT_ACTION_Y;
	if (key == M_L || key == M_L2 || key == SDLK_PAGEUP) return ACT_PAGE_UP;
	if (key == M_R || key == M_R2 || key == SDLK_PAGEDOWN) return ACT_PAGE_DOWN;
	return ACT_NONE;
}

static MenuAction g_held_menu_act = ACT_NONE;
static int g_held_menu_key = -1;
static Uint32 g_held_menu_start_ticks = 0;
static Uint32 g_held_menu_last_repeat_ticks = 0;

static inline bool is_repeatable_menu_action(MenuAction act) {
	return (act == ACT_UP || act == ACT_DOWN || act == ACT_LEFT || act == ACT_RIGHT ||
	        act == ACT_PAGE_UP || act == ACT_PAGE_DOWN ||
	        act == ACT_ACTION_X || act == ACT_ACTION_Y);
}

static inline void handle_menu_press(int key) {
	MenuAction act = map_input_to_menu_action(key);
	if (act != ACT_NONE) {
		Uint32 now_ticks = SDL_GetTicks();
		last_menu_input_time = now_ticks;
		menu_dispatch_action(act);
		if (is_repeatable_menu_action(act)) {
			g_held_menu_act = act;
			g_held_menu_key = key;
			g_held_menu_start_ticks = now_ticks;
			g_held_menu_last_repeat_ticks = now_ticks;
		} else {
			g_held_menu_act = ACT_NONE;
			g_held_menu_key = -1;
		}
	}
}

static inline void handle_menu_release(int key) {
	if (key == g_held_menu_key || map_input_to_menu_action(key) == g_held_menu_act) {
		g_held_menu_act = ACT_NONE;
		g_held_menu_key = -1;
	}
}

static inline void process_menu_key_repeat() {
	if (!menu_active || g_held_menu_act == ACT_NONE || g_held_menu_key < 0) {
		g_held_menu_act = ACT_NONE;
		return;
	}

	// 1. Double-check physical hardware button state in joyButtons
	if (g_held_menu_key >= 0 && g_held_menu_key < SDL_JOYSTICK_BUTTON_MAX) {
		if (!joyButtons[g_held_menu_key].isPressed) {
			// Physical button has been released -> Stop repeating immediately
			g_held_menu_act = ACT_NONE;
			g_held_menu_key = -1;
			return;
		}
	}

	Uint32 now_ticks = SDL_GetTicks();
	Uint32 held_duration = now_ticks - g_held_menu_start_ticks;
	if (held_duration < 250) return; // 250ms initial debounce

	Uint32 interval = 120; // 0 - 0.6s: 120ms
	if (held_duration >= 2000) interval = 15;      // > 2.0s: 15ms (hyper fast)
	else if (held_duration >= 1200) interval = 30; // 1.2s - 2.0s: 30ms (fast)
	else if (held_duration >= 600) interval = 60;  // 0.6s - 1.2s: 60ms (medium)

	if (now_ticks - g_held_menu_last_repeat_ticks >= interval) {
		g_held_menu_last_repeat_ticks = now_ticks;
		menu_dispatch_action(g_held_menu_act);
	}
}

static float ljoy_axis_x = 0.0f;
static float ljoy_axis_y = 0.0f;
static int   ljoy_vk_dir = 0; // SDLK_UP / DOWN / LEFT / RIGHT / 0
static Uint32 ljoy_vk_start_ticks = 0;
static Uint32 ljoy_vk_last_repeat_ticks = 0;

static inline void update_vk_ljoy_dir() {
	if (!vk_active || menu_active) {
		ljoy_vk_dir = 0;
		return;
	}
	float ax = fabs(ljoy_axis_x);
	float ay = fabs(ljoy_axis_y);
	float thresh = (ljoy_vk_dir != 0) ? 9000.0f : 14000.0f;
	int new_dir = 0;
	if (ax > thresh || ay > thresh) {
		if (ax >= ay) {
			new_dir = (ljoy_axis_x < 0.0f) ? SDLK_LEFT : SDLK_RIGHT;
		} else {
			new_dir = (ljoy_axis_y < 0.0f) ? SDLK_UP : SDLK_DOWN;
		}
	}
	if (new_dir != ljoy_vk_dir) {
		ljoy_vk_dir = new_dir;
		if (ljoy_vk_dir != 0) {
			Uint32 now = SDL_GetTicks();
			ljoy_vk_start_ticks = now;
			ljoy_vk_last_repeat_ticks = now;
			vk_handle_key(ljoy_vk_dir);
		}
	}
}

static inline void process_vk_ljoy_repeat() {
	if (!vk_active || menu_active || ljoy_vk_dir == 0) {
		ljoy_vk_dir = 0;
		return;
	}
	Uint32 now = SDL_GetTicks();
	if (now - ljoy_vk_start_ticks < 240) return;
	if (now - ljoy_vk_last_repeat_ticks >= 110) {
		ljoy_vk_last_repeat_ticks = now;
		vk_handle_key(ljoy_vk_dir);
	}
}

void *startCapturing(void *args)
{
	int key = 0;

	while (capturing)
	{
		SDL_Event event;
		if (SDL_WaitEventTimeout(&event, 10))
		{
			do
			{
				switch (event.type)
				{
				case SDL_QUIT:
					capturing = false;
					sendKey(-1, true);
					fflush(stderr);
					break;

				case SDL_JOYHATMOTION:
				{
					Uint8 hatVal = event.jhat.value;
					struct HatMapEntry {
						Uint8 mask;
						int button;
					} hat_maps[4] = {
						{ (Uint8)SDL_HAT_UP,    g_config.hat_map.hat_up_target },
						{ (Uint8)SDL_HAT_DOWN,  g_config.hat_map.hat_down_target },
						{ (Uint8)SDL_HAT_LEFT,  g_config.hat_map.hat_left_target },
						{ (Uint8)SDL_HAT_RIGHT, g_config.hat_map.hat_right_target }
					};

					for (int i = 0; i < 4; i++) {
						bool now_pressed = (hatVal & hat_maps[i].mask) != 0;
						int btn = hat_maps[i].button;
						if (btn >= 0 && now_pressed != joyButtons[btn].isPressed) {
							if (now_pressed && btn != M_select) {
								hotkey_pressed = false;
							}
							j_btn = btn;
							joyButtons[btn].isPressed = now_pressed;
							key = btn;

							if (menu_active) {
								if (now_pressed) {
									handle_menu_press(key);
								} else {
									handle_menu_release(key);
								}
							} else if (vk_active) {
								if (now_pressed) {
									int mapped_sdl_key = 0;
									if (key == M_UP) mapped_sdl_key = SDLK_UP;
									else if (key == M_DOWN) mapped_sdl_key = SDLK_DOWN;
									else if (key == M_LEFT) mapped_sdl_key = SDLK_LEFT;
									else if (key == M_RIGHT) mapped_sdl_key = SDLK_RIGHT;
									if (mapped_sdl_key != 0) vk_handle_key(mapped_sdl_key);
								}
							} else {
								int mapped_key = key;
								if (key == M_UP) {
									mapped_key = SDLK_UP;
									if (rotate == 1) mapped_key = SDLK_RIGHT;
									else if (rotate == 2) mapped_key = SDLK_LEFT;
									if (use_mouse && now_pressed) updateMouse(mapped_key);
								} else if (key == M_DOWN) {
									mapped_key = SDLK_DOWN;
									if (rotate == 1) mapped_key = SDLK_LEFT;
									else if (rotate == 2) mapped_key = SDLK_RIGHT;
									if (use_mouse && now_pressed) updateMouse(mapped_key);
								} else if (key == M_LEFT) {
									mapped_key = SDLK_LEFT;
									if (rotate == 1) mapped_key = SDLK_UP;
									else if (rotate == 2) mapped_key = SDLK_DOWN;
									if (use_mouse && now_pressed) updateMouse(mapped_key);
								} else if (key == M_RIGHT) {
									mapped_key = SDLK_RIGHT;
									if (rotate == 1) mapped_key = SDLK_DOWN;
									else if (rotate == 2) mapped_key = SDLK_UP;
									if (use_mouse && now_pressed) updateMouse(mapped_key);
								}
								if (!use_mouse) {
									sendKey(mapped_key, now_pressed);
								}
							}
						}
					}
					break;
				}

				case SDL_JOYBUTTONDOWN:
				case SDL_JOYBUTTONUP:
				{
					if (event.jbutton.button >= M_UP && event.jbutton.button <= M_RIGHT)
					{
						if (rotate == 1) {
							if (event.jbutton.button == M_UP) event.jbutton.button = M_RIGHT;
							else if (event.jbutton.button == M_DOWN) event.jbutton.button = M_LEFT;
							else if (event.jbutton.button == M_LEFT) event.jbutton.button = M_UP;
							else if (event.jbutton.button == M_RIGHT) event.jbutton.button = M_DOWN;
						} else if (rotate == 2) {
							if (event.jbutton.button == M_UP) event.jbutton.button = M_LEFT;
							else if (event.jbutton.button == M_DOWN) event.jbutton.button = M_RIGHT;
							else if (event.jbutton.button == M_LEFT) event.jbutton.button = M_DOWN;
							else if (event.jbutton.button == M_RIGHT) event.jbutton.button = M_UP;
						}
					}

					key = event.jbutton.button;
					j_btn = key;
					
					if (event.type == SDL_JOYBUTTONDOWN) {
						if (event.jbutton.button < SDL_JOYSTICK_BUTTON_MAX) {
							joyButtons[event.jbutton.button].isPressed = true;
						}
						if (key == M_select) {
							bool other_pressed = false;
							for (int i = 0; i < SDL_JOYSTICK_BUTTON_MAX; i++) {
								if (i != M_select && joyButtons[i].isPressed) {
									other_pressed = true;
									break;
								}
							}
							if (!other_pressed) {
								hotkey_pressed = true;
								hotkey_press_time = SDL_GetTicks();
								hotkey_triggered_menu = false;
							} else {
								hotkey_pressed = false;
							}
						} else {
							hotkey_pressed = false;
						}
					} else if (event.type == SDL_JOYBUTTONUP) {
						if (event.jbutton.button < SDL_JOYSTICK_BUTTON_MAX) {
							joyButtons[event.jbutton.button].isPressed = false;
						}
						if (key == M_select) {
							hotkey_pressed = false;
							hotkey_triggered_menu = false;
						}
					}

					if (key == M_QUIT1 || key == M_QUIT2 || key == M_MENU) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							capturing = false;
							sendKey(-1, true);
						}
						break;
					}

					if (menu_active) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							handle_menu_press(key);
						} else if (event.type == SDL_JOYBUTTONUP) {
							handle_menu_release(key);
						}
						break;
					}

					if (vk_active) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							if (key == M_L3) {
								vk_active = false;
								vk_last_file_val = 0;
								sendKey(M_L3, true);
								FILE* fk = fopen("/tmp/freej2me_kb", "w");
								if (fk) {
									fprintf(fk, "0");
									fclose(fk);
								}
								break;
							}
							int mapped_sdl_key = 0;
							if (key == M_UP) mapped_sdl_key = SDLK_UP;
							else if (key == M_DOWN) mapped_sdl_key = SDLK_DOWN;
							else if (key == M_LEFT) mapped_sdl_key = SDLK_LEFT;
							else if (key == M_RIGHT) mapped_sdl_key = SDLK_RIGHT;
							else if (key == M_A) mapped_sdl_key = SDLK_RETURN;
							else if (key == M_X) mapped_sdl_key = SDLK_x;
							else if (key == M_B) {
								sendKbAction(0);
							}
							if (mapped_sdl_key != 0) vk_handle_key(mapped_sdl_key);
						}
						break;
					}

					bool btn_pressed = (event.jbutton.state == SDL_PRESSED);

					if (key == M_UP) {
						if (use_mouse && btn_pressed) updateMouse(SDLK_UP);
						if (!use_mouse) sendKey(SDLK_UP, btn_pressed);
					} else if (key == M_DOWN) {
						if (use_mouse && btn_pressed) updateMouse(SDLK_DOWN);
						if (!use_mouse) sendKey(SDLK_DOWN, btn_pressed);
					} else if (key == M_LEFT) {
						if (use_mouse && btn_pressed) updateMouse(SDLK_LEFT);
						if (!use_mouse) sendKey(SDLK_LEFT, btn_pressed);
					} else if (key == M_RIGHT) {
						if (use_mouse && btn_pressed) updateMouse(SDLK_RIGHT);
						if (!use_mouse) sendKey(SDLK_RIGHT, btn_pressed);
					} else if (key == M_A) {
						if (use_mouse) {
							touch_pressed = btn_pressed;
							crosshair_visible = true;
							last_crosshair_activity_time = SDL_GetTicks();
							sendTouchEvent((int)cursor_x, (int)cursor_y, touch_pressed);
						} else {
							sendKey(SDLK_w, btn_pressed); // 119 -> Action / OK / Num5
						}
					} else if (key == M_B) {
						sendKey(SDLK_0, btn_pressed); // 48 -> Num0 / Back
					} else if (key == M_Y) {
						sendKey(SDLK_q, btn_pressed); // 113 -> KeyStar (*)
					} else if (key == M_X) {
						sendKey(SDLK_RETURN, btn_pressed); // 13 -> KeyPound (#)
					} else if (key == M_select) {
						sendKey(SDLK_e, btn_pressed); // 101 -> Softkey Trái (SoftL) / Menu
					} else if (key == M_start) {
						sendKey(SDLK_r, btn_pressed); // 114 -> Softkey Phải (SoftR) / Thoát
					} else if (key == M_L) {
						sendKey(SDLK_7, btn_pressed); // 55 -> Num1
					} else if (key == M_R) {
						sendKey(SDLK_9, btn_pressed); // 57 -> Num3
					} else if (key == M_L2) {
						sendKey(SDLK_1, btn_pressed); // 49 -> Num7
					} else if (key == M_R2) {
						sendKey(SDLK_3, btn_pressed); // 51 -> Num9
					} else if (key == M_VolP) {
						sendKey(SDLK_u, btn_pressed);
					} else if (key == M_VolS) {
						sendKey(SDLK_d, btn_pressed);
					} else if (key == M_QUIT1 || key == M_QUIT2 || key == M_MENU) {
						if (btn_pressed) {
							capturing = false;
							sendKey(-1, true);
						}
					} else if (key == M_L3) {
						if (btn_pressed) {
							vk_active = true;
							vk_last_file_val = 1;
							vk_row = 0;
							vk_col = 0;
							sendKey(M_L3, true);
							FILE* fk = fopen("/tmp/freej2me_kb", "w");
							if (fk) {
								fprintf(fk, "1");
								fclose(fk);
							}
						}
					} else if (key == M_R3) {
						if (btn_pressed) {
							use_mouse = !use_mouse;
							if (use_mouse) {
								release_rjoy_keys();
								if (cursor_x <= 0.0f && cursor_y <= 0.0f && source_width > 0 && source_height > 0) {
									cursor_x = (float)source_width * 0.5f;
									cursor_y = (float)source_height * 0.5f;
								}
								crosshair_visible = true;
								last_crosshair_activity_time = SDL_GetTicks();
							} else {
								if (touch_pressed) {
									touch_pressed = false;
									sendTouchEvent((int)cursor_x, (int)cursor_y, false);
								}
								crosshair_visible = false;
							}
						}
					}
					break;
				}

				case SDL_JOYAXISMOTION:
				{
					if (event.jaxis.axis == 0) {
						ljoy_axis_x = (float)event.jaxis.value;
						if (vk_active && !menu_active) {
							update_vk_ljoy_dir();
						}
					} else if (event.jaxis.axis == 1) {
						ljoy_axis_y = (float)event.jaxis.value;
						if (vk_active && !menu_active) {
							update_vk_ljoy_dir();
						}
					} else if (event.jaxis.axis == 2) {
						rjoy_axis_x = (float)event.jaxis.value;
						if (!use_mouse && !menu_active && !vk_active) {
							bool want_left = rjoy_key_left ? (rjoy_axis_x < -8000.0f) : (rjoy_axis_x < -12000.0f);
							bool want_right = rjoy_key_right ? (rjoy_axis_x > 8000.0f) : (rjoy_axis_x > 12000.0f);
							if (want_left != rjoy_key_left) {
								rjoy_key_left = want_left;
								sendKey(SDLK_j, rjoy_key_left);
							}
							if (want_right != rjoy_key_right) {
								rjoy_key_right = want_right;
								sendKey(SDLK_l, rjoy_key_right);
							}
						}
					} else if (event.jaxis.axis == 3) {
						rjoy_axis_y = (float)event.jaxis.value;
						if (!use_mouse && !menu_active && !vk_active) {
							bool want_up = rjoy_key_up ? (rjoy_axis_y < -8000.0f) : (rjoy_axis_y < -12000.0f);
							bool want_down = rjoy_key_down ? (rjoy_axis_y > 8000.0f) : (rjoy_axis_y > 12000.0f);
							if (want_up != rjoy_key_up) {
								rjoy_key_up = want_up;
								sendKey(SDLK_i, rjoy_key_up);
							}
							if (want_down != rjoy_key_down) {
								rjoy_key_down = want_down;
								sendKey(SDLK_k, rjoy_key_down);
							}
						}
					}
					break;
				}

				case SDL_KEYDOWN:
				case SDL_KEYUP:
				{
					key = event.key.keysym.sym;

					if (event.type == SDL_KEYDOWN) {
						if (key == SDLK_HOME || key == M_QUIT1 || key == M_QUIT2 || key == M_MENU) {
							capturing = false;
							sendKey(-1, true);
							break;
						}
						if (key == SDLK_ESCAPE) {
							if (menu_active) cancel_and_close_menu();
							else open_menu();
							break;
						}
					}

					if (menu_active) {
						if (event.type == SDL_KEYDOWN) {
							handle_menu_press(key);
						} else if (event.type == SDL_KEYUP) {
							handle_menu_release(key);
						}
						break;
					}

					if (vk_active) {
						if (event.type == SDL_KEYDOWN) {
							if (key == SDLK_BACKSPACE) sendKbAction(0);
							else vk_handle_key(key);
						}
						break;
					}

					if (key == SDLK_UP) {
						if (rotate == 1) key = SDLK_RIGHT;
						else if (rotate == 2) key = SDLK_LEFT;
						if (use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					} else if (key == SDLK_DOWN) {
						if (rotate == 1) key = SDLK_LEFT;
						else if (rotate == 2) key = SDLK_RIGHT;
						if (use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					} else if (key == SDLK_LEFT) {
						if (rotate == 1) key = SDLK_UP;
						else if (rotate == 2) key = SDLK_DOWN;
						if (use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					} else if (key == SDLK_RIGHT) {
						if (rotate == 1) key = SDLK_DOWN;
						else if (rotate == 2) key = SDLK_UP;
						if (use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					}
					
					if (!use_mouse) {
						sendKey(key, event.key.state == SDL_PRESSED);
					}
					break;
				}

				case SDL_MOUSEMOTION:
				{
					if (g_dest.w > 0 && g_dest.h > 0 && source_width > 0 && source_height > 0) {
						if (event.motion.x >= g_dest.x && event.motion.x < g_dest.x + g_dest.w &&
							event.motion.y >= g_dest.y && event.motion.y < g_dest.y + g_dest.h) {
							cursor_x = (float)(event.motion.x - g_dest.x) * (float)source_width / (float)g_dest.w;
							cursor_y = (float)(event.motion.y - g_dest.y) * (float)source_height / (float)g_dest.h;
							crosshair_visible = true;
							last_crosshair_activity_time = SDL_GetTicks();
							if (touch_pressed) {
								sendTouchEvent((int)cursor_x, (int)cursor_y, true);
							}
						}
					}
					break;
				}

				case SDL_MOUSEBUTTONDOWN:
				case SDL_MOUSEBUTTONUP:
				{
					if (event.button.button == SDL_BUTTON_LEFT) {
						if (g_dest.w > 0 && g_dest.h > 0 && source_width > 0 && source_height > 0) {
							if (event.button.x >= g_dest.x && event.button.x < g_dest.x + g_dest.w &&
								event.button.y >= g_dest.y && event.button.y < g_dest.y + g_dest.h) {
								cursor_x = (float)(event.button.x - g_dest.x) * (float)source_width / (float)g_dest.w;
								cursor_y = (float)(event.button.y - g_dest.y) * (float)source_height / (float)g_dest.h;
							}
						}
						bool pressed = (event.type == SDL_MOUSEBUTTONDOWN);
						touch_pressed = pressed;
						if (pressed) {
							crosshair_visible = true;
						}
						last_crosshair_activity_time = SDL_GetTicks();
						sendTouchEvent((int)cursor_x, (int)cursor_y, pressed);
					}
					break;
				}
				}
			} while (SDL_PollEvent(&event));
			fflush(stderr);
		}
		
		if (menu_active) {
			process_menu_key_repeat();
		} else if (vk_active) {
			process_vk_ljoy_repeat();
		} else {
			ljoy_vk_dir = 0;
		}
		if (!capturing) break;
		tick();
	}
	fflush(stderr);
	pthread_exit(NULL);
}

void defaultKeymap()
{
	KEY_LEFT = (g_config.key_map.key_left != 0) ? g_config.key_map.key_left : M_Y;
	KEY_RIGHT = (g_config.key_map.key_right != 0) ? g_config.key_map.key_right : M_A;
	KEY_OK = (g_config.key_map.key_ok != 0) ? g_config.key_map.key_ok : M_X;
	KEY_STAR = (g_config.key_map.key_star != 0) ? g_config.key_map.key_star : M_select;
	KEY_POUND = (g_config.key_map.key_pound != 0) ? g_config.key_map.key_pound : M_start;
	KEY_1 = (g_config.key_map.key_1 != 0) ? g_config.key_map.key_1 : M_L;
	KEY_3 = (g_config.key_map.key_3 != 0) ? g_config.key_map.key_3 : M_R;
	KEY_7 = (g_config.key_map.key_7 != 0) ? g_config.key_map.key_7 : M_L2;
	KEY_9 = (g_config.key_map.key_9 != 0) ? g_config.key_map.key_9 : M_R2;
	KEY_0 = (g_config.key_map.key_0 != 0) ? g_config.key_map.key_0 : M_B;
}

static pid_t g_child_java_pid = -1;

// Smart Dynamic Power Boost for RG35XXH (Allwinner H700 Cortex-A53 + Mali-G31).
// - Starts boosted for 5s so JVM startup & C2 JIT warmup run at full 1512/648 MHz.
// - Automatically drops to eco/ondemand while Menu is open or when Java CPU load is light (<35% of 1 core).
// - Immediately boosts to 1512 MHz CPU + 648 MHz GPU when load >= 55% of 1 core (e.g. 3D M3G/Micro3D).
// - Restores original governor & GPU min_freq automatically on exit.
struct HwBoostGuard {
	std::string orig_cpu_gov;
	std::string orig_gpu_min;
	bool initialized = false;
	bool boosted = false;
	bool disabled = false;
	bool forced = false;
	Uint32 start_ticks = 0;
	Uint32 last_sample_ticks = 0;
	Uint32 last_high_load_ticks = 0;
	int high_load_streak = 0;
	unsigned long long last_proc_ticks = 0;
	long clk_tck = 100;

	static std::string readSysfs(const char* path) {
		std::ifstream f(path);
		std::string val;
		if (f.is_open()) std::getline(f, val);
		return val;
	}

	static bool writeSysfs(const char* path, const std::string& val) {
		std::ofstream f(path);
		if (!f.is_open()) return false;
		f << val;
		return f.good();
	}

	static unsigned long long readProcCpuTicks(pid_t pid) {
		if (pid <= 0) return 0;
		char path[64];
		snprintf(path, sizeof(path), "/proc/%d/stat", (int)pid);
		std::ifstream f(path);
		if (!f.is_open()) return 0;
		std::string line;
		if (!std::getline(f, line)) return 0;
		size_t rparen = line.rfind(')');
		if (rparen == std::string::npos || rparen + 2 >= line.size()) return 0;
		std::istringstream iss(line.substr(rparen + 2));
		std::string tok;
		// Field 3 is state (index 0 after ") "), utime is field 14 (index 11), stime is field 15 (index 12)
		unsigned long long utime = 0, stime = 0;
		for (int i = 0; i <= 12 && (iss >> tok); ++i) {
			if (i == 11) utime = strtoull(tok.c_str(), nullptr, 10);
			if (i == 12) stime = strtoull(tok.c_str(), nullptr, 10);
		}
		return utime + stime;
	}

	void init() {
		if (initialized) return;
		initialized = true;
		clk_tck = sysconf(_SC_CLK_TCK);
		if (clk_tck <= 0) clk_tck = 100;

		const char* no_boost = getenv("FREEJ2ME_NO_BOOST");
		if (no_boost && strcmp(no_boost, "1") == 0) {
			disabled = true;
			return;
		}
		const char* force_boost = getenv("FREEJ2ME_FORCE_BOOST");
		if (force_boost && strcmp(force_boost, "1") == 0) {
			forced = true;
		}

		orig_cpu_gov = readSysfs("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor");
		orig_gpu_min = readSysfs("/sys/class/devfreq/gpu/min_freq");
		start_ticks = SDL_GetTicks();
		last_high_load_ticks = start_ticks;
		setBoost(true, "startup warmup");
	}

	void setBoost(bool on, const char* reason) {
		if (disabled || !initialized) return;
		if (on == boosted) return;
		if (on) {
			bool cpu_ok = writeSysfs("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", "performance");
			bool gpu_ok = writeSysfs("/sys/class/devfreq/gpu/min_freq", "648000000");
			if (cpu_ok || gpu_ok) {
				boosted = true;
				printf("[BOOST] ON  (1512MHz CPU / 648MHz GPU) [%s]\n", reason);
				fflush(stdout);
			}
		} else {
			if (!orig_cpu_gov.empty()) {
				writeSysfs("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", orig_cpu_gov);
			}
			writeSysfs("/sys/class/devfreq/gpu/min_freq", orig_gpu_min.empty() ? "0" : orig_gpu_min);
			boosted = false;
			printf("[BOOST] ECO (ondemand CPU / auto GPU) [%s]\n", reason);
			fflush(stdout);
		}
	}

	void update(pid_t java_pid, bool in_menu) {
		if (disabled || !initialized) return;
		if (forced) {
			setBoost(true, "forced");
			return;
		}
		if (in_menu) {
			high_load_streak = 0;
			last_sample_ticks = 0;
			setBoost(false, "menu eco");
			return;
		}

		Uint32 now = SDL_GetTicks();
		// Keep full boost during initial 5s JVM/JIT warmup
		if (now - start_ticks < 5000) {
			setBoost(true, "warmup");
			return;
		}

		if (last_sample_ticks == 0) {
			last_sample_ticks = now;
			last_proc_ticks = readProcCpuTicks(java_pid);
			return;
		}

		Uint32 dt_ms = now - last_sample_ticks;
		if (dt_ms < 1000) return;

		unsigned long long cur_ticks = readProcCpuTicks(java_pid);
		unsigned long long delta_ticks = (cur_ticks >= last_proc_ticks) ? (cur_ticks - last_proc_ticks) : 0;
		last_sample_ticks = now;
		last_proc_ticks = cur_ticks;

		// Percentage of 1 full CPU core (0..400%)
		double core_pct = ((double)delta_ticks * 1000.0 / (double)clk_tck) / (double)dt_ms * 100.0;

		// Hysteresis: require 2 consecutive seconds >= 75% to boost ON, and 5s < 30% to drop to ECO
		if (core_pct >= 75.0) {
			high_load_streak++;
			last_high_load_ticks = now;
			if (high_load_streak >= 2) {
				setBoost(true, "high load");
			}
		} else {
			high_load_streak = 0;
			if (core_pct >= 30.0) {
				last_high_load_ticks = now;
			} else if (now - last_high_load_ticks >= 5000) {
				setBoost(false, "light load eco");
			}
		}
	}

	void restore() {
		if (!initialized) return;
		if (boosted) {
			if (!orig_cpu_gov.empty()) {
				writeSysfs("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", orig_cpu_gov);
			}
			writeSysfs("/sys/class/devfreq/gpu/min_freq", orig_gpu_min.empty() ? "0" : orig_gpu_min);
			boosted = false;
		}
	}

	~HwBoostGuard() { restore(); }
};

static HwBoostGuard g_hw_boost;

void hw_boost_tick(bool in_menu) {
	g_hw_boost.update(g_child_java_pid, in_menu);
}

int sdl2_core_main(int argc, char* argv[], const DeviceConfig& config)
{
	init_session_logger();
	setup_crash_signals();
	g_config = config;
	defaultKeymap();

	if (argc < 2) {
		log_sdl_crash("Argument Error", "Too few arguments provided to sdl_interface (usage: ./sdl_interface <game.jar> [width] [height] [soundLevel]).");
		exit(0);
	}

	int scale_quality = 1;
	const char* jar_path = argv[1];
	const char* width_str = (argc >= 3) ? argv[2] : "320";
	const char* height_str = (argc >= 4) ? argv[3] : "240";
	const char* sound_str = (argc >= 5) ? argv[4] : "100";

	log_session_event("SYS_START", "Launcher", "FreeJ2ME Native Launcher started. Initial JAR: %s (Res: %sx%s, Sound: %s)", jar_path, width_str, height_str, sound_str);

	source_width = atoi(width_str);
	if (source_width <= 0) source_width = 320;
	source_height = atoi(height_str);
	if (source_height <= 0) source_height = 240;

	rotate = g_config.default_rotation;
	c_rotation = rotate;

	display_width = (g_config.screen_width > 0) ? g_config.screen_width : 640;
	display_height = (g_config.screen_height > 0) ? g_config.screen_height : 480;

	std::string jpath(jar_path);
	size_t last_slash = jpath.find_last_of("/\\");
	std::string jar_filename = (last_slash != std::string::npos) ? jpath.substr(last_slash + 1) : jpath;
	if (jar_filename.length() > 4 && (jar_filename.substr(jar_filename.length() - 4) == ".jar" || jar_filename.substr(jar_filename.length() - 4) == ".JAR")) {
		jar_filename = jar_filename.substr(0, jar_filename.length() - 4);
	}

	c_sessionNames.clear();
	c_sessionNames.push_back(jar_filename);
	last_selected_game_name = jar_filename;
	c_sessionIndex = 0;
	c_sessionCount = 1;

	std::string initial_root = jpath;
	if (last_slash != std::string::npos) {
		initial_root = jpath.substr(0, last_slash);
	} else {
		initial_root = "/mnt/mmc/ROMS/J2ME";
	}
	c_rootPath = initial_root;

	c_sessionSpeeds.clear();
	c_sessionSpeeds.push_back(1.0f);
	c_sessionResolutions.clear();
	c_sessionResolutions.push_back(std::to_string(source_width) + "x" + std::to_string(source_height));
	c_sessionPresetRotations.clear();
	c_sessionPresetRotations.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 0));
	c_sessionPresetScaleQualities.clear();
	c_sessionPresetScaleQualities.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 1));
	c_sessionSwap0And2.clear();
	c_sessionSwap0And2.push_back(0);

	write_freej2me_state();

	g_hw_boost.init();

	init(scale_quality);
	initButtonStates();

	// Initialize POSIX Shared Memory framebuffers (only when GLES 3.2 is active)
	if (g_use_gles) {
		if (g_shm.create("freej2me_fb")) {
			printf("[SHM] Created double-buffered shared memory framebuffer: %s (%zu KB)\n",
			       g_shm.path().c_str(), ShmFramebuffer::SHM_TOTAL_BYTES / 1024);
			fflush(stdout);
		} else {
			printf("[SHM] Warning: failed to create shared memory, falling back to stdin pipe.\n");
			fflush(stdout);
		}
		if (g_cmd_shm.create("freej2me_cmd")) {
			printf("[GLES2D] Created 2D GPU command buffer SHM: %s (%zu KB)\n",
			       g_cmd_shm.path().c_str(), ShmFramebuffer::SHM_TOTAL_BYTES / 1024);
			fflush(stdout);
		}
	}

	int pipe_video[2];
	int pipe_keys[2];
	if (pipe(pipe_video) == 0 && pipe(pipe_keys) == 0) {
		pid_t pid = fork();
		if (pid == 0) {
			close(pipe_video[0]);
			close(pipe_keys[1]);
			dup2(pipe_video[1], STDOUT_FILENO);
			close(pipe_video[1]);
			dup2(pipe_keys[0], STDIN_FILENO);
			close(pipe_keys[0]);
			setenv("FREEJ2ME_EMBEDDED", "1", 1);
			if (g_shm.valid()) {
				setenv("FREEJ2ME_SHM_PATH", g_shm.path().c_str(), 1);
			}
			if (g_cmd_shm.valid()) {
				setenv("FREEJ2ME_CMD_SHM_PATH", g_cmd_shm.path().c_str(), 1);
			}

			const char* java_env = getenv("JAVA_BIN");
			const char* java_candidates[] = {
				java_env ? java_env : "",
				"/opt/zulu/bin/java",
				"/opt/muos/share/emulator/freej2me/jre/bin/java",
				"/mnt/mmc/MUOS/emulator/freej2me/jre/bin/java",
				"./jre/bin/java",
				"java"
			};
			const char* java_bin = "java";
			for (const char* jc : java_candidates) {
				if (jc && jc[0] != '\0' && access(jc, X_OK) == 0) {
					java_bin = jc;
					break;
				}
			}

			const char* jar_candidates[] = {
				"freej2me-sdl.jar",
				"./freej2me-sdl.jar",
				"/opt/muos/share/emulator/freej2me/freej2me-sdl.jar",
				"/mnt/mmc/MUOS/emulator/freej2me/freej2me-sdl.jar",
				"build/freej2me-sdl.jar",
				"./build/freej2me-sdl.jar"
			};
			const char* jar_bin = "freej2me-sdl.jar";
			for (const char* jc : jar_candidates) {
				if (access(jc, R_OK) == 0) {
					jar_bin = jc;
					break;
				}
			}

			const char* max_heap_arg = (g_config.java_max_heap && g_config.java_max_heap[0]) ? g_config.java_max_heap : "-Xmx512m";
			const char* min_heap_arg = (g_config.java_min_heap && g_config.java_min_heap[0]) ? g_config.java_min_heap : "-Xms32m";

			execlp(java_bin, java_bin,
			       "-Xverify:none",
			       "-XX:MaxGCPauseMillis=8",
			       min_heap_arg,
			       max_heap_arg,
			       "-jar", jar_bin,
			       jar_path, width_str, height_str, sound_str,
			       (char*)NULL);
			_exit(1);
		} else if (pid > 0) {
			close(pipe_video[1]);
			close(pipe_keys[0]);
			dup2(pipe_video[0], STDIN_FILENO);
			close(pipe_video[0]);
			dup2(pipe_keys[1], STDERR_FILENO);
			close(pipe_keys[1]);
			g_child_java_pid = pid;
		}
	}
	
	if (pthread_create(&t_capturing, 0, &startCapturing, NULL))
	{
		std::cout << "Unable to start thread, exiting ..." << std::endl;
		log_sdl_crash("Thread Creation Failed", "Unable to start video capture pthread.");
		SDL_Quit();
		return 1;
	}

	startStreaming();
	pthread_join(t_capturing, NULL);
	if (g_child_java_pid > 0) {
		kill(g_child_java_pid, SIGTERM);
		waitpid(g_child_java_pid, NULL, WNOHANG);
	}
	g_shm.destroy();
	g_cmd_shm.destroy();
	SDL_ShowCursor(false);
	SDL_Quit();
	return 0;
}
