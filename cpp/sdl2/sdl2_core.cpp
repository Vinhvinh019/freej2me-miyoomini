/*
Anbu, an interface between FreeJ2ME emulator and SDL2
Shared Core Engine (sdl2_core)
*/

#include "sdl2_core.h"
#include "loading_asset.h"
#include "ui_renderer.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <sstream>
#include <pthread.h>
#include <SDL2/SDL.h>
#include <sys/select.h>
#include "cJSON.h"
#include "font8x8.h"
#include "zip_utils.h"
#include <dirent.h>
#include <algorithm>
#include <sys/stat.h>
/// Crash log
#include <signal.h>
#include <time.h>
#include <unistd.h>
#if defined(__linux__) && !defined(__ANDROID__)
#include <execinfo.h>
#endif
#include <sys/time.h>
#include <cstdarg>
/// End crash log
static DeviceConfig g_config;
/// Crash log

// Forward declaration of session variables used in logging
extern int c_sessionIndex;
extern std::vector<std::string> c_sessionNames;

static std::string g_session_log_path = "";
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;

static void log_session_event(const char* tag, const char* actor, const char* format, ...)
{
	pthread_mutex_lock(&g_log_mutex);
	struct timeval tv;
	gettimeofday(&tv, NULL);
	time_t now = tv.tv_sec;
	char time_str[64];
	struct tm tm_info;
	localtime_r(&now, &tm_info);
	strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &tm_info);
	char time_ms[80];
	snprintf(time_ms, sizeof(time_ms), "%s.%03d", time_str, (int)(tv.tv_usec / 1000));

	char msg_buf[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(msg_buf, sizeof(msg_buf), format, args);
	va_end(args);

	char full_line[2048];
	if (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionNames.size()) {
		snprintf(full_line, sizeof(full_line), "[%s] [%s] [%s] %s (Active: %s [%d/%d])\n",
			time_ms, tag ? tag : "EVENT", actor ? actor : "System", msg_buf,
			c_sessionNames[c_sessionIndex].c_str(), c_sessionIndex + 1, (int)c_sessionNames.size());
	} else {
		snprintf(full_line, sizeof(full_line), "[%s] [%s] [%s] %s\n",
			time_ms, tag ? tag : "EVENT", actor ? actor : "System", msg_buf);
	}

	if (!g_session_log_path.empty()) {
		FILE* f = fopen(g_session_log_path.c_str(), "a");
		if (f) {
			fputs(full_line, f);
			fflush(f);
			fclose(f);
		}
	}
	pthread_mutex_unlock(&g_log_mutex);
}

static void init_session_logger()
{
	mkdir("logs", 0777);

	time_t now = time(NULL);
	char time_str[64];
	struct tm tm_info;
	localtime_r(&now, &tm_info);
	strftime(time_str, sizeof(time_str), "%Y%m%d_%H%M%S", &tm_info);

	g_session_log_path = "logs/session_" + std::string(time_str) + ".log";

	// Cleanup old logs if > 30 files
	DIR* dir = opendir("logs");
	if (dir) {
		std::vector<std::string> log_files;
		struct dirent* entry;
		while ((entry = readdir(dir)) != NULL) {
			std::string name = entry->d_name;
			if (name.rfind("session_", 0) == 0 && name.length() > 4 && name.substr(name.length() - 4) == ".log") {
				log_files.push_back(name);
			}
		}
		closedir(dir);

		if (log_files.size() > 30) {
			std::sort(log_files.begin(), log_files.end());
			size_t to_delete = log_files.size() - 30;
			for (size_t i = 0; i < to_delete; i++) {
				std::string del_path = "logs/" + log_files[i];
				remove(del_path.c_str());
			}
		}
	}

	// Update latest.log as a symlink
	unlink("logs/latest.log");
	symlink(("session_" + std::string(time_str) + ".log").c_str(), "logs/latest.log");

	char abs_buf[PATH_MAX];
	if (realpath(g_session_log_path.c_str(), abs_buf)) {
		setenv("FREEJ2ME_SESSION_LOG", abs_buf, 1);
	} else {
		setenv("FREEJ2ME_SESSION_LOG", g_session_log_path.c_str(), 1);
	}
}

// Crash Logger for SDL2 Core
static void log_sdl_crash(const char* title, const char* details)
{
	log_session_event("CRASH_ERROR", "Native", "%s: %s", title ? title : "SDL Core", details ? details : "");
}

static void sdl_crash_signal_handler(int sig, siginfo_t *info, void *context)
{
	const char* sig_name = "UNKNOWN_SIGNAL";
	switch(sig) {
		case SIGSEGV: sig_name = "SIGSEGV (Segmentation Fault)"; break;
		case SIGABRT: sig_name = "SIGABRT (Abort)"; break;
		case SIGFPE:  sig_name = "SIGFPE (Floating Point Exception)"; break;
		case SIGILL:  sig_name = "SIGILL (Illegal Instruction)"; break;
		case SIGBUS:  sig_name = "SIGBUS (Bus Error)"; break;
		case SIGTERM: sig_name = "SIGTERM (Termination Request)"; break;
	}

	log_session_event("CRASH_ERROR", "Native", "Fatal Signal: %s (Code: %d) at address: %p", sig_name, sig, info ? info->si_addr : 0);

	signal(sig, SIG_DFL);
	raise(sig);
}

static void setup_crash_signals()
{
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_sigaction = sdl_crash_signal_handler;
	sa.sa_flags = SA_SIGINFO;

	sigaction(SIGSEGV, &sa, NULL);
	sigaction(SIGABRT, &sa, NULL);
	sigaction(SIGFPE,  &sa, NULL);
	sigaction(SIGILL,  &sa, NULL);
	sigaction(SIGBUS,  &sa, NULL);
}
/// end crash log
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

SDL_Renderer *mRenderer;
SDL_Texture *mTexture;
SDL_Texture *romTexture;
SDL_Texture *mBackground;
SDL_Texture *mOverlay;
SDL_Texture *romOverlay;
SDL_Window *mWindow;

SDL_Joystick *g_joystick = NULL;

// Crosshair / Pointer state
float cursor_x = 0.0f;
float cursor_y = 0.0f;
bool crosshair_visible = false;
bool touch_pressed = false;
uint32_t last_crosshair_activity_time = 0;
float rjoy_axis_x = 0.0f;
float rjoy_axis_y = 0.0f;
bool use_mouse = 0;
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
    }  
}  	

#define VKEY_LJOY_UP     0x5001
#define VKEY_LJOY_DOWN   0x5002
#define VKEY_LJOY_LEFT   0x5003
#define VKEY_LJOY_RIGHT  0x5004

#define VKEY_RJOY_UP     0x5005
#define VKEY_RJOY_DOWN   0x5006
#define VKEY_RJOY_LEFT   0x5007
#define VKEY_RJOY_RIGHT  0x5008

bool state_ljoy_up = false;
bool state_ljoy_down = false;
bool state_ljoy_left = false;
bool state_ljoy_right = false;

bool state_rjoy_up = false;
bool state_rjoy_down = false;
bool state_rjoy_left = false;
bool state_rjoy_right = false;

uint32_t m_timer=0;
uint32_t j_btn=0;

// Virtual Keyboard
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

static const char** get_vk_row(int row) {
    if (vk_mode == VK_MODE_SYM)   return (const char**)VK_SYM[row];
    if (vk_mode == VK_MODE_UPPER) return (const char**)VK_UPPER[row];
    return (const char**)VK_LOWER[row];
}

static int count_vk_row(int row) {
    const char** r = get_vk_row(row);
    int n = 0;
    while (n < 12 && r[n] != nullptr) n++;
    return n;
}

static void vk_poll_state() {
    uint32_t now = SDL_GetTicks();
    if (now - vk_last_poll < 50) return;
    vk_last_poll = now;
    FILE* f = fopen("/tmp/freej2me_kb", "r");
    if (!f) return;
    int val = 0;
    if (fscanf(f, "%d", &val) == 1) {
        bool new_active = (val >= 1);
        vk_is_form_textbox = (val == 2);
        if (new_active && !vk_active) {
            vk_row = 0; vk_col = 0; vk_mode = VK_MODE_LOWER;
        }
        vk_active = new_active;
    }
    fclose(f);
}

static pthread_mutex_t g_pipe_stderr_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_ui_mutex = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;

static void sendKbChar(char c) {
    unsigned char bytes[5];
    bytes[0] = 0x30;
    bytes[1] = (unsigned char)c;
    bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    pthread_mutex_lock(&g_pipe_stderr_mutex);
    fwrite(&bytes, sizeof(char), 5, stderr);
    fflush(stderr);
    pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

static void sendKbAction(int action) {
    unsigned char bytes[5];
    bytes[0] = 0x40;
    bytes[1] = (unsigned char)action;
    bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    pthread_mutex_lock(&g_pipe_stderr_mutex);
    fwrite(&bytes, sizeof(char), 5, stderr);
    fflush(stderr);
    pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

#define VK_FONT_W 8
#define VK_FONT_H 8
#define VK_FONT_SCALE 2

static float get_key_weight(const char* label) {
    if (!label) return 1.0f;
    if (strcmp(label, "Space") == 0) return 2.4f;
    if (strcmp(label, "Shift") == 0) return 1.5f;
    if (strcmp(label, "OK") == 0)    return 1.6f;
    if (strcmp(label, "<-") == 0)    return 1.5f;
    return 1.0f;
}

static int vk_draw_string(SDL_Renderer* r, const char* s, int x, int y, int scale, SDL_Color col) {
    draw_string(r, std::string(s), x, y, scale, col);
    return (int)strlen(s) * VK_FONT_W * scale;
}

static int vk_string_width(const char* s, int scale) {
    return (int)strlen(s) * VK_FONT_W * scale;
}

static void draw_keyboard(SDL_Renderer* renderer, int vx, int vy, int vw, int vh) {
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

static bool vk_handle_key(int sdl_key) {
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

uint32_t btn2keycode(uint32_t btn)
{
	if (btn == M_UP) return SDLK_UP;
	if (btn == M_DOWN) return SDLK_DOWN;
	if (btn == M_LEFT) return SDLK_LEFT;
	if (btn == M_RIGHT) return SDLK_RIGHT;
	return 0;
}

void tick()
{
	if(j_btn>=M_UP && j_btn<=M_RIGHT)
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
					event.key.keysym.sym=btn2keycode(j_btn);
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
			if (m_timer)
				m_timer = 0;
		}
	}
}

void sendTouchEvent(int x, int y, bool pressed)
{
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (source_width > 0 && x >= source_width) x = source_width - 1;
	if (source_height > 0 && y >= source_height) y = source_height - 1;

	unsigned char bytes [5];
	bytes[0] = (unsigned char)(0x10 | (pressed ? 1 : 0));
	bytes[1] = (unsigned char)((x >> 8) & 0xFF);
	bytes[2] = (unsigned char)(x & 0xFF);
	bytes[3] = (unsigned char)((y >> 8) & 0xFF);
	bytes[4] = (unsigned char)(y & 0xFF);

	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(bytes, sizeof(unsigned char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

void sendKey(int key, bool pressed)
{
	unsigned char bytes [5];
	bytes[0] = (char) (use_mouse << 4) | pressed;
	
	if(use_mouse)
	{
		int mx = (int)cursor_x;
		int my = (int)cursor_y;
		bytes[1] = (char) (mx >> 8 & 0xFF);
		bytes[2] = (char) (mx & 0xFF);
		bytes[3] = (char) (my >> 8 & 0xFF);
		bytes[4] = (char) (my & 0xFF);
	}
	else
	{
		bytes[1] = (char) (key >> 24 & 0xFF);
		bytes[2] = (char) (key >> 16 & 0xFF);
		bytes[3] = (char) (key >> 8 & 0xFF);
		bytes[4] = (char) (key & 0xFF);
	}
	
	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

void sendCommandToJava(unsigned char cmd_id, int value)
{
	unsigned char bytes [5];
	bytes[0] = 0x20;
	bytes[1] = cmd_id;
	bytes[2] = (unsigned char) (value >> 16 & 0xFF);
	bytes[3] = (unsigned char) (value >> 8 & 0xFF);
	bytes[4] = (unsigned char) (value & 0xFF);
	
	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

bool sendQuitEvent()
{
	SDL_Event* quit = new SDL_Event();
	quit->type = SDL_QUIT;
	SDL_PushEvent(quit);
	return true;
}

SDL_Rect getDestinationRect(int source_width,int source_height)
{
	double scale= std::min( (double) display_width/source_width, (double) display_height/source_height );
	int w = source_width * scale, h = source_height * scale;
	g_dest = { (display_width - w )/2, (display_height - h)/2, w, h };
	return g_dest;
}

int readExactTimeout(unsigned char* buffer, size_t count, int timeout_ms)
{
	int fd = fileno(stdin);
	size_t bytes_read = 0;
	while (bytes_read < count) {
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(fd, &fds);
		
		struct timeval tv;
		tv.tv_sec = timeout_ms / 1000;
		tv.tv_usec = (timeout_ms % 1000) * 1000;
		
		int ret = select(fd + 1, &fds, NULL, NULL, &tv);
		if (ret > 0) {
			ssize_t chunk = read(fd, buffer + bytes_read, count - bytes_read);
			if (chunk <= 0) {
				if (chunk < 0 && (errno == EINTR || errno == EAGAIN)) {
					continue;
				}
				return -1;
			}
			bytes_read += chunk;
		} else if (ret == 0) {
			if (bytes_read == 0) {
				return 0;
			}
		} else {
			if (errno == EINTR || errno == EAGAIN) {
				continue;
			}
			return -1;
		}
	}
	return 1;
}

int readFrameHeaderSync(unsigned char header[8], int timeout_ms)
{
	int state = readExactTimeout(header, 2, timeout_ms);
	if (state <= 0) return state;

	// Automatically slide window to lock onto 0x55 0xAA frame sync bytes
	while (header[0] != 0x55 || header[1] != (unsigned char)0xAA) {
		header[0] = header[1];
		state = readExactTimeout(&header[1], 1, timeout_ms);
		if (state <= 0) return state;
	}

	// Read remaining 6 bytes of frame header
	state = readExactTimeout(&header[2], 6, timeout_ms);
	return state;
}

int updateFrameTimeout(size_t num_chars, unsigned char* buffer, int timeout_ms)
{
	return readExactTimeout(buffer, num_chars, timeout_ms);
}

// Menu State and UI Drawing
enum MenuLevel {
    MENU_LEVEL_MAIN = 0,
    MENU_LEVEL_SETTINGS,
    MENU_LEVEL_RMS,
    MENU_LEVEL_RMS_LIST,
    MENU_LEVEL_CHEAT
};
MenuLevel c_menuLevel = MENU_LEVEL_MAIN;
int c_submenuSettingsIndex = 0;  // 0..3: Hiển thị (Độ phân giải, Xoay, Mượt, FPS), 4..7: Điều khiển (Phím di chuyển, Phím OK, Wizard, Mã phím)
int c_submenuRmsIndex = 0;       // 0: Tạo file lưu, 1: Đọc file lưu, 2: Xóa dữ liệu
int selected_rms_file_idx = 0;
std::vector<std::string> c_rmsFilesList;

inline float get_settings_raw_y(int index) {
    if (index < 4) {
        return 30.0f + (float)index * 38.0f;
    } else {
        return 216.0f + (float)(index - 4) * 38.0f;
    }
}

struct CheatField {
    std::string full_id;    // "className#fieldName" or "Screen#fieldName"
    std::string class_name; // "className" or "Screen"
    std::string name;       // "fieldName"
    std::string type_tag;   // "i" or "b"
    int value;
    int orig_value;
};
std::vector<CheatField> c_allCheatFields;    // Fresh snapshot from Java
std::vector<CheatField> c_cheatCandidates;   // Narrowed down search results
int c_cheatTotalMemoryFields = 0;
int c_cheatScanCount = 0;                   // 0: Chưa quét (xem bộ nhớ), 1: First Scan, 2+: Next Scan
bool c_cheatFilterEditing = false;
int c_cheatTargetValue = 0;
int c_cheatSelectedIndex = 0;
float anim_cheat_scroll = 0.0f;
Uint32 c_cheatToastTime = 0;
std::string c_cheatToastMsg = "";

bool fetch_memory_from_java() {
    c_allCheatFields.clear();
    remove("/tmp/freej2me_cheat_fields");
    remove("/tmp/freej2me_cheat_fields.tmp");
    sendCommandToJava(0x16, 0); // CMD_CHEAT_GET_FIELDS

    int waited = 0;
    while (access("/tmp/freej2me_cheat_fields", F_OK) != 0 && waited < 1200) {
        SDL_Delay(25);
        waited += 25;
    }
    SDL_Delay(15);

    FILE* f = fopen("/tmp/freej2me_cheat_fields", "r");
    if (!f) return false;

    char line[512];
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

void on_open_cheat_menu() {
    c_cheatToastTime = 0;
    fetch_memory_from_java();

    if (c_cheatScanCount == 0) {
        c_cheatCandidates.clear();
        c_cheatFilterEditing = false;
        c_cheatSelectedIndex = 0;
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

void load_cheat_fields() {
    on_open_cheat_menu();
}

void execute_first_scan(int target_val) {
    c_cheatCandidates.clear();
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

void execute_next_scan(int target_val) {
    std::vector<CheatField> narrowed;
    for (const auto& item : c_cheatCandidates) {
        if (item.value == target_val) {
            narrowed.push_back(item);
        }
    }
    c_cheatCandidates = narrowed;
    c_cheatScanCount++;
    c_cheatFilterEditing = false;
    c_cheatSelectedIndex = c_cheatCandidates.empty() ? -1 : 0;
    anim_cheat_scroll = 0.0f;
    c_cheatToastMsg = "Lọc tiếp (Lần " + std::to_string(c_cheatScanCount) + "): Còn " + std::to_string(c_cheatCandidates.size()) + " ứng viên (= " + std::to_string(target_val) + ")";
    c_cheatToastTime = SDL_GetTicks() + 2500;
}

void reset_cheat_search() {
    c_cheatScanCount = 0;
    c_cheatFilterEditing = false;
    c_cheatCandidates.clear();
    c_cheatSelectedIndex = 0;
    anim_cheat_scroll = 0.0f;
    c_cheatToastMsg = "Đã đặt lại tìm kiếm (New Scan)";
    c_cheatToastTime = SDL_GetTicks() + 2000;
}

void apply_cheat_field(int index) {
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

bool menu_active = false;
static Uint32 last_menu_input_time = 0;
int c_menuSelectedIndex = 0;
int c_rotation = 0;
float c_speedMultiplier = 1.2f;
int c_scaleQuality = 0;
bool c_showKey = false;
int c_showFpsPosition = 0;
bool c_runInBackground = false;
int c_dpadMode = 0;   // 0: Phím điều hướng, 1: Phím số 2 4 6 8
int c_okKeyMode = 0;  // 0: Phím giữa, 1: Phím số 5
int c_sessionIndex = 0;
int c_sessionCount = 1;
std::vector<std::string> c_sessionNames;
std::vector<float> c_sessionSpeeds;
std::vector<std::string> c_sessionResolutions;
std::vector<std::vector<int>> c_sessionPresetRotations;
std::vector<std::vector<int>> c_sessionPresetScaleQualities;
std::vector<int> c_sessionDpadModes;
std::vector<int> c_sessionOkKeyModes;
std::vector<SDL_Texture*> c_sessionTextures;

const struct ResolutionPreset {
    int w;
    int h;
    const char* label;
} RESOLUTION_PRESETS[] = {
    { 128, 128, "128x128" },
    { 128, 160, "128x160" },
    { 240, 320, "240x320" },
    { 320, 240, "320x240" },
    { 360, 640, "360x640" },
    { 640, 480, "640x480" }
};
const int NUM_RESOLUTION_PRESETS = sizeof(RESOLUTION_PRESETS) / sizeof(RESOLUTION_PRESETS[0]);

int c_resolutionIndex = 2; // Default 240x320

int c_switcherIndex = 0;
bool new_game_menu_active = false;
bool move_game_dialog_active = false;
int selected_new_game_idx = 0;
std::string last_selected_game_name = "";
std::vector<std::string> new_game_files;
std::vector<std::string> new_game_names;
std::vector<SDL_Texture*> new_game_textures;
std::vector<bool> new_game_icon_requested;
std::vector<Uint32> new_game_icon_check_time;
std::vector<Uint32> new_game_icon_request_time;

bool request_scan_new_games = false;
bool request_apply_menu = false;
bool request_cancel_menu = false;
bool request_back_to_main_menu = false;

// Menu Animation States (Smooth Interpolation)
float anim_menu_y = 156.0f;
float anim_menu_alpha = 0.0f;
float anim_main_menu_scroll = 0.0f;
float anim_settings_scroll = 0.0f;
float anim_rms_y = 100.0f;
float anim_rms_list_scroll = 0.0f;
float anim_switcher_x = 0.0f;
float anim_grid_col = 0.0f;
float anim_grid_row = 0.0f;
float anim_grid_scroll = 0.0f;
float anim_window_offset_y = 0.0f;
float anim_vk_shift_y = 0.0f;
Uint32 last_anim_ticks = 0;

std::string c_rootPath = "";

void read_freej2me_state() {
    std::ifstream file("freej2me_state.txt");
    if (file.is_open()) {
        std::string line1, line2, line3, line4, line5, line6, line7, line8, line9, line10;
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
                    preset_sqs.push_back(0);
                }
                c_sessionPresetScaleQualities.push_back(preset_sqs);
            }
            int targetIdx = (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionPresetScaleQualities.size()) ? c_sessionIndex : 0;
            if (!c_sessionPresetScaleQualities.empty() && targetIdx < (int)c_sessionPresetScaleQualities.size()) {
                if (c_resolutionIndex >= 0 && c_resolutionIndex < (int)c_sessionPresetScaleQualities[targetIdx].size()) {
                    c_scaleQuality = c_sessionPresetScaleQualities[targetIdx][c_resolutionIndex];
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
        file.close();

        // Ensure all session configuration arrays match c_sessionCount
        while (c_sessionSpeeds.size() < (size_t)c_sessionCount) {
            c_sessionSpeeds.push_back(1.0f);
        }
        while (c_sessionResolutions.size() < (size_t)c_sessionCount) {
            c_sessionResolutions.push_back("320x240");
        }
        while (c_sessionPresetRotations.size() < (size_t)c_sessionCount) {
            c_sessionPresetRotations.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 0));
        }
        while (c_sessionPresetScaleQualities.size() < (size_t)c_sessionCount) {
            c_sessionPresetScaleQualities.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 0));
        }
        while (c_sessionDpadModes.size() < (size_t)c_sessionCount) {
            c_sessionDpadModes.push_back(0);
        }
        while (c_sessionOkKeyModes.size() < (size_t)c_sessionCount) {
            c_sessionOkKeyModes.push_back(0);
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
}

void write_freej2me_state() {
    FILE* fp = fopen("freej2me_state.txt", "w");
    if (fp) {
        // Line 1: active session
        fprintf(fp, "%d\n", c_sessionIndex);
        // Line 2: session count
        fprintf(fp, "%d\n", c_sessionCount);
        // Line 3: session names
        for (size_t i = 0; i < c_sessionNames.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%s", c_sessionNames[i].c_str());
        }
        fprintf(fp, "\n");
        // Line 4: rootPath
        fprintf(fp, "%s\n", c_rootPath.c_str());
        // Line 5: speeds
        for (size_t i = 0; i < c_sessionSpeeds.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%.1f", c_sessionSpeeds[i]);
        }
        fprintf(fp, "\n");
        // Line 6: resolutions
        for (size_t i = 0; i < c_sessionResolutions.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%s", c_sessionResolutions[i].c_str());
        }
        fprintf(fp, "\n");
        // Line 7: preset rotations
        for (size_t i = 0; i < c_sessionPresetRotations.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            for (size_t r = 0; r < c_sessionPresetRotations[i].size(); r++) {
                if (r > 0) fprintf(fp, ",");
                fprintf(fp, "%d", c_sessionPresetRotations[i][r]);
            }
        }
        fprintf(fp, "\n");
        // Line 8: preset scale qualities
        for (size_t i = 0; i < c_sessionPresetScaleQualities.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            for (size_t r = 0; r < c_sessionPresetScaleQualities[i].size(); r++) {
                if (r > 0) fprintf(fp, ",");
                fprintf(fp, "%d", c_sessionPresetScaleQualities[i][r]);
            }
        }
        fprintf(fp, "\n");
        // Line 9: dpad modes
        for (size_t i = 0; i < c_sessionDpadModes.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionDpadModes[i]);
        }
        fprintf(fp, "\n");
        // Line 10: ok key modes
        for (size_t i = 0; i < c_sessionOkKeyModes.size(); i++) {
            if (i > 0) fprintf(fp, "|");
            fprintf(fp, "%d", c_sessionOkKeyModes[i]);
        }
        fprintf(fp, "\n");
        fclose(fp);
    }
}

void free_new_game_textures() {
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

void scan_new_games(SDL_Renderer* renderer) {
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

void load_session_icons(SDL_Renderer* renderer) {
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

void free_session_icons() {
    pthread_mutex_lock(&g_ui_mutex);
    for (auto tex : c_sessionTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    c_sessionTextures.clear();
    pthread_mutex_unlock(&g_ui_mutex);
}

bool hotkey_pressed = false;
Uint32 hotkey_press_time = 0;
bool hotkey_triggered_menu = false;

int orig_rotation = 0;
float orig_speedMultiplier = 1.2f;
int orig_resolutionIndex = 2;
int orig_scaleQuality = 0;
bool orig_showKey = false;
int orig_showFpsPosition = 0;
bool orig_runInBackground = false;
int orig_dpadMode = 0;
int orig_okKeyMode = 0;
int orig_sessionIndex = 0;
std::vector<std::vector<int>> orig_sessionPresetRotations;
std::vector<std::vector<int>> orig_sessionPresetScaleQualities;
std::vector<float> orig_sessionSpeeds;
std::vector<std::string> orig_sessionResolutions;
std::vector<int> orig_sessionDpadModes;
std::vector<int> orig_sessionOkKeyModes;

void open_menu() {
    pthread_mutex_lock(&g_ui_mutex);
    hotkey_pressed = false;
    int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
    sendKey(select_key, false);

    read_freej2me_state();

    load_session_icons(mRenderer);

    orig_rotation = c_rotation;
    orig_speedMultiplier = c_speedMultiplier;
    orig_resolutionIndex = c_resolutionIndex;
    orig_scaleQuality = c_scaleQuality;
    orig_showKey = c_showKey;
    orig_showFpsPosition = c_showFpsPosition;
    orig_runInBackground = c_runInBackground;
    orig_dpadMode = c_dpadMode;
    orig_okKeyMode = c_okKeyMode;
    orig_sessionIndex = c_sessionIndex;
    orig_sessionPresetRotations = c_sessionPresetRotations;
    orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
    orig_sessionSpeeds = c_sessionSpeeds;
    orig_sessionResolutions = c_sessionResolutions;
    orig_sessionDpadModes = c_sessionDpadModes;
    orig_sessionOkKeyModes = c_sessionOkKeyModes;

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
    last_anim_ticks = 0;

    sendCommandToJava(0x01, 0);
    log_session_event("MENU_OPEN", "User", "System menu opened");
    pthread_mutex_unlock(&g_ui_mutex);
}

void apply_and_close_menu() {
    pthread_mutex_lock(&g_ui_mutex);
    hotkey_pressed = false;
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

    // Revert unselected resolutions/sessions to original saved values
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

    // Commit only the active resolution and active settings (sync rotation and scaleQuality to all sessions for this resolution)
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
    if (c_runInBackground != orig_runInBackground) {
        orig_runInBackground = c_runInBackground;
        sendCommandToJava(0x07, c_runInBackground ? 1 : 0);
    }
    if (c_dpadMode != orig_dpadMode) {
        orig_dpadMode = c_dpadMode;
        sendCommandToJava(0x11, c_dpadMode);
    }
    if (c_okKeyMode != orig_okKeyMode) {
        orig_okKeyMode = c_okKeyMode;
        sendCommandToJava(0x12, c_okKeyMode);
    }

    sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
    write_freej2me_state();

    log_session_event("MENU_APPLY", "User", "Menu applied: sess=%d/%d, res=%s, rot=%d, spd=%.1f, dpad=%d, ok=%d",
                      c_sessionIndex, c_sessionCount, RESOLUTION_PRESETS[c_resolutionIndex].label, c_rotation, c_speedMultiplier, c_dpadMode, c_okKeyMode);
    pthread_mutex_unlock(&g_ui_mutex);
}

void cancel_and_close_menu() {
    pthread_mutex_lock(&g_ui_mutex);
    if (c_sessionCount == 0) {
        pthread_mutex_unlock(&g_ui_mutex);
        log_session_event("SYS_EXIT", "User", "Cancelled menu with 0 sessions, exiting emulator.");
        capturing = false;
        sendQuitEvent();
        exit(0);
        return;
    }

    hotkey_pressed = false;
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

    c_speedMultiplier = orig_speedMultiplier;
    c_runInBackground = orig_runInBackground;
    c_resolutionIndex = orig_resolutionIndex;
    c_rotation = orig_rotation;
    c_scaleQuality = orig_scaleQuality;
    c_showFpsPosition = orig_showFpsPosition;
    c_dpadMode = orig_dpadMode;
    c_okKeyMode = orig_okKeyMode;
    c_sessionIndex = orig_sessionIndex;

    sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
    log_session_event("MENU_CANCEL", "User", "Menu cancelled and closed");
    pthread_mutex_unlock(&g_ui_mutex);
}

static const float SPEED_STEPS[] = {
    0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f, 2.0f,
    2.5f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f
};
static const int NUM_SPEED_STEPS = sizeof(SPEED_STEPS) / sizeof(SPEED_STEPS[0]);

int get_closest_speed_step_index(float speed) {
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

void scan_rms_backup_files() {
    c_rmsFilesList.clear();
    selected_rms_file_idx = 0;
    anim_rms_list_scroll = 0.0f;

    std::string root = c_rootPath;
    if (root.empty()) {
        root = "/mnt/mmc/ROMS/J2ME";
    }
    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) {
        root.pop_back();
    }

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
        // Sort descending (newest first)
        std::sort(c_rmsFilesList.begin(), c_rmsFilesList.end(), std::greater<std::string>());
    }
}

void handle_menu_change(bool right) {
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
            case 2: // Chạy ẩn dưới nền
                c_runInBackground = !c_runInBackground;
                break;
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
            case 2: { // Mượt hình ảnh
                c_scaleQuality = 1 - c_scaleQuality;
                for (size_t s = 0; s < c_sessionPresetScaleQualities.size(); s++) {
                    if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                        c_sessionPresetScaleQualities[s][c_resolutionIndex] = c_scaleQuality;
                    }
                }
                break;
            }
            case 3: { // Hiển thị FPS
                c_showFpsPosition = (c_showFpsPosition + dir + 5) % 5;
                break;
            }
            case 4: // Loại phím di chuyển
                c_dpadMode = 1 - c_dpadMode;
                if (currentTarget >= 0 && currentTarget < (int)c_sessionDpadModes.size()) {
                    c_sessionDpadModes[currentTarget] = c_dpadMode;
                }
                break;
            case 5: // Loại phím OK
                c_okKeyMode = 1 - c_okKeyMode;
                if (currentTarget >= 0 && currentTarget < (int)c_sessionOkKeyModes.size()) {
                    c_sessionOkKeyModes[currentTarget] = c_okKeyMode;
                }
                break;
            case 6: // Thiết lập bàn phím
                break;
            case 7: // Hiển thị mã phím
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
        if (c_cheatScanCount == 0 || c_cheatFilterEditing) {
            c_cheatTargetValue += dir;
        } else if (c_cheatSelectedIndex < 0) {
            if (dir > 0) c_cheatSelectedIndex = -1; // Right -> Quét mới
            else c_cheatSelectedIndex = -2;         // Left -> Lọc tiếp
        } else if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
            c_cheatCandidates[c_cheatSelectedIndex].value += dir;
        }
    }
}

enum ConfirmType {
    CONFIRM_NONE = 0,
    CONFIRM_CLOSE_GAME,
    CONFIRM_DELETE_GAME,
    CONFIRM_EXIT_APP,
    CONFIRM_CLEAR_RMS,
    CONFIRM_DELETE_RMS_FILE
};

ConfirmType confirm_dialog_type = CONFIRM_NONE;
int confirm_target_idx = -1;
std::string confirm_target_name = "";
int confirm_selected_option = 1;

bool move_file(const std::string& src, const std::string& dst) {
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

enum MoveDialogItemType {
    MOVE_ITEM_RENAME,
    MOVE_ITEM_FOLDER
};

struct MoveDialogItem {
    MoveDialogItemType type;
    std::string display_label;
    std::string target_path; // New filename for RENAME or folder path for FOLDER
};

int selected_folder_idx = 0;
int move_target_game_idx = -1;
std::string move_target_game_name = "";
MidletInfo move_target_midlet_info;
std::vector<MoveDialogItem> move_dialog_items;

static bool move_game_file_exists(const std::string& path) {
    struct stat st;
    return (stat(path.c_str(), &st) == 0);
}

void open_move_game_dialog(int target_idx) {
    pthread_mutex_lock(&g_ui_mutex);
    if (target_idx < 0 || target_idx >= (int)new_game_files.size()) {
        pthread_mutex_unlock(&g_ui_mutex);
        return;
    }

    move_target_game_idx = target_idx;
    move_target_game_name = new_game_names[target_idx];
    move_target_midlet_info.name.clear();
    move_target_midlet_info.version.clear();
    move_dialog_items.clear();
    selected_folder_idx = 0;

    std::string root = c_rootPath;
    if (root.empty()) {
        root = "/mnt/mmc/ROMS/J2ME";
    }
    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) {
        root.pop_back();
    }

    std::string src_jar = root + "/" + new_game_files[target_idx];
    extract_midlet_info_from_jar(src_jar, move_target_midlet_info);

    // If MIDlet name is available and different from the current game name, add [RENAME] option as the first item
    if (!move_target_midlet_info.name.empty() && move_target_midlet_info.name != move_target_game_name) {
        std::string base_name = move_target_midlet_info.name;
        std::string test_path = root + "/" + base_name + ".jar";
        std::string new_file = base_name + ".jar";

        if (move_game_file_exists(test_path)) {
            if (!move_target_midlet_info.version.empty()) {
                std::string ver_name = base_name + " (v" + move_target_midlet_info.version + ")";
                test_path = root + "/" + ver_name + ".jar";
                if (!move_game_file_exists(test_path)) {
                    new_file = ver_name + ".jar";
                } else {
                    base_name = ver_name;
                    int count = 1;
                    while (true) {
                        std::string num_name = base_name + " (" + std::to_string(count) + ")";
                        test_path = root + "/" + num_name + ".jar";
                        if (!move_game_file_exists(test_path)) {
                            new_file = num_name + ".jar";
                            break;
                        }
                        count++;
                    }
                }
            } else {
                int count = 1;
                while (true) {
                    std::string num_name = base_name + " (" + std::to_string(count) + ")";
                    test_path = root + "/" + num_name + ".jar";
                    if (!move_game_file_exists(test_path)) {
                        new_file = num_name + ".jar";
                        break;
                    }
                    count++;
                }
            }
        }
        move_dialog_items.push_back({ MOVE_ITEM_RENAME, "[RENAME] " + new_file, new_file });
    }

    std::string parent_path = ".";
    std::string current_dir_name = root;
    size_t pos = root.find_last_of("/\\");
    if (pos != std::string::npos) {
        parent_path = root.substr(0, pos);
        if (parent_path.empty()) parent_path = "/";
        current_dir_name = root.substr(pos + 1);
    }

    std::vector<std::pair<std::string, std::string>> sibling_folders;
    DIR* dir = opendir(parent_path.c_str());
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") continue;

            std::string full_path = (parent_path == "/") ? ("/" + name) : (parent_path + "/" + name);
            struct stat st;
            if (stat(full_path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
                if (name != current_dir_name) {
                    sibling_folders.push_back({ name, full_path });
                }
            }
        }
        closedir(dir);
    }

    std::sort(sibling_folders.begin(), sibling_folders.end());
    for (const auto& p : sibling_folders) {
        move_dialog_items.push_back({ MOVE_ITEM_FOLDER, "[DIR] " + p.first, p.second });
    }

    move_game_dialog_active = true;
    pthread_mutex_unlock(&g_ui_mutex);
}

void execute_move_game() {
    pthread_mutex_lock(&g_ui_mutex);
    if (move_target_game_idx < 0 || move_target_game_idx >= (int)new_game_files.size()) {
        move_game_dialog_active = false;
        pthread_mutex_unlock(&g_ui_mutex);
        return;
    }
    if (selected_folder_idx < 0 || selected_folder_idx >= (int)move_dialog_items.size()) {
        move_game_dialog_active = false;
        pthread_mutex_unlock(&g_ui_mutex);
        return;
    }

    std::string filename = new_game_files[move_target_game_idx];
    std::string game_name = new_game_names[move_target_game_idx];

    std::string src_dir = c_rootPath;
    if (src_dir.empty()) src_dir = "/mnt/mmc/ROMS/J2ME";
    while (src_dir.length() > 1 && (src_dir.back() == '/' || src_dir.back() == '\\')) {
        src_dir.pop_back();
    }

    const auto& item = move_dialog_items[selected_folder_idx];

    if (item.type == MOVE_ITEM_RENAME) {
        std::string new_file = item.target_path;
        std::string src_jar = src_dir + "/" + filename;
        std::string dst_jar = src_dir + "/" + new_file;

        if (!move_file(src_jar, dst_jar)) {
            printf("[execute_move_game] Failed to rename %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);
            log_session_event("GAME_RENAME", "User", "Failed to rename game '%s' to '%s'", filename.c_str(), new_file.c_str());
        } else {
            printf("[execute_move_game] Renamed %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);
            log_session_event("GAME_RENAME", "User", "Renamed game '%s' -> '%s' (Directory: %s)", filename.c_str(), new_file.c_str(), src_dir.c_str());

            std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + game_name + ".bmp";
            remove(bmp_path.c_str());
            std::string png_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + game_name + ".png";
            remove(png_path.c_str());

            std::string new_game_name = new_file.substr(0, new_file.length() - 4);
            last_selected_game_name = new_game_name;

            for (size_t i = 0; i < c_sessionNames.size(); i++) {
                if (c_sessionNames[i] == game_name) {
                    c_sessionNames[i] = new_game_name;
                    break;
                }
            }
            write_freej2me_state();

            // Refresh và sort lại toàn bộ danh sách game
            scan_new_games(mRenderer);

            // Tìm vị trí mới của game sau khi đã sort
            int new_idx = 0;
            for (int i = 0; i < (int)new_game_names.size(); i++) {
                if (new_game_names[i] == new_game_name) {
                    new_idx = i;
                    break;
                }
            }
            selected_new_game_idx = new_idx;

            // Yêu cầu Java sinh icon mới cho tên mới
            if (new_idx >= 0 && new_idx < (int)new_game_icon_requested.size()) {
                new_game_icon_requested[new_idx] = true;
                new_game_icon_request_time[new_idx] = SDL_GetTicks();
                new_game_icon_check_time[new_idx] = SDL_GetTicks();
                sendCommandToJava(0x0D, new_idx);
            }
        }
    } else { // MOVE_ITEM_FOLDER
        std::string target_dir = item.target_path;
        std::string src_jar = src_dir + "/" + filename;
        std::string dst_jar = target_dir + "/" + filename;

        if (!move_file(src_jar, dst_jar)) {
            printf("[execute_move_game] Failed to move %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);
            log_session_event("GAME_MOVE", "User", "Failed to move game '%s' to '%s'", filename.c_str(), target_dir.c_str());
        } else {
            printf("[execute_move_game] Moved %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);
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

    move_game_dialog_active = false;
    pthread_mutex_unlock(&g_ui_mutex);
}

void execute_delete_game() {
    pthread_mutex_lock(&g_ui_mutex);
    if (confirm_target_idx >= 0 && confirm_target_idx < (int)new_game_files.size()) {
        std::string filename = new_game_files[confirm_target_idx];
        std::string game_name = new_game_names[confirm_target_idx];

        std::string src_dir = c_rootPath;
        if (src_dir.empty()) src_dir = "/mnt/mmc/ROMS/J2ME";
        while (src_dir.length() > 1 && (src_dir.back() == '/' || src_dir.back() == '\\')) {
            src_dir.pop_back();
        }
        std::string jar_path = src_dir + "/" + filename;
        remove(jar_path.c_str());
        log_session_event("GAME_DELETE", "User", "Deleted game '%s' (File: %s)", game_name.c_str(), jar_path.c_str());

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
    pthread_mutex_unlock(&g_ui_mutex);
}

void draw_move_game_dialog(SDL_Renderer* renderer) {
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

void draw_confirm_dialog(SDL_Renderer* renderer) {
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

void draw_menu_ui(SDL_Renderer* renderer) {
    SDL_Rect menu_box = { 24, (int)(16 + anim_window_offset_y + 0.5f), 592, 448 };

    if (c_menuLevel == MENU_LEVEL_MAIN) {
        ui_draw_window_frame(renderer, menu_box, "CẤU HÌNH HỆ THỐNG");

        // Session Switcher Tray
        SDL_Rect tray_rect = { 38, (int)(50 + anim_window_offset_y + 0.5f), 564, 84 };
        if (c_menuSelectedIndex == 0) {
            ui_draw_rounded_box(renderer, tray_rect, 8, UITheme::CARD_BG_ACTIVE);
            ui_draw_rounded_border(renderer, tray_rect, 8, UITheme::ACCENT_CYAN);
        } else {
            ui_draw_rounded_box(renderer, tray_rect, 8, SDL_Color{ 16, 21, 32, 255 });
            ui_draw_rounded_border(renderer, tray_rect, 8, UITheme::CARD_BORDER);
        }

        SDL_Rect clip_rect = { 42, (int)(52 + anim_window_offset_y + 0.5f), 556, 80 };
        SDL_RenderSetClipRect(renderer, &clip_rect);

        int icon_size = 64;
        int icon_spacing = 82;
        int center_x = 320;
        float start_x = (float)center_x - (anim_switcher_x * (float)icon_spacing) - (float)icon_size / 2.0f;
        int icon_y = (int)(58 + anim_window_offset_y + 0.5f);

        for (int i = 0; i <= c_sessionCount; i++) {
            int x = (int)(start_x + i * icon_spacing + 0.5f);
            SDL_Rect card_rect = { x - 2, icon_y - 2, icon_size + 4, icon_size + 4 };
            
            ui_draw_rounded_box(renderer, card_rect, 8, SDL_Color{ 22, 28, 42, 255 });
            ui_draw_rounded_border(renderer, card_rect, 8, UITheme::CARD_BORDER);

            if (i == 0) {
                SDL_Rect plus_rect = { x + 2, icon_y + 2, icon_size - 4, icon_size - 4 };
                ui_draw_rounded_box(renderer, plus_rect, 6, SDL_Color{ 22, 32, 48, 255 });
                ui_draw_rounded_border(renderer, plus_rect, 6, UITheme::ACCENT_CYAN);
                draw_string_centered(renderer, "+", x + icon_size / 2, icon_y + (icon_size - 16) / 2, 2, UITheme::ACCENT_CYAN);
            } else {
                int sess_idx = i - 1;
                SDL_Rect dest_rect = { x + 2, icon_y + 2, icon_size - 4, icon_size - 4 };
                if (sess_idx < (int)c_sessionTextures.size() && c_sessionTextures[sess_idx] != nullptr) {
                    SDL_RenderCopy(renderer, c_sessionTextures[sess_idx], NULL, &dest_rect);
                } else {
                    ui_draw_rounded_box(renderer, dest_rect, 6, SDL_Color{ 45, 55, 78, 255 });
                    std::string label = (sess_idx < (int)c_sessionNames.size()) ? c_sessionNames[sess_idx] : ("G" + std::to_string(sess_idx + 1));
                    if (label.length() > 3) label = label.substr(0, 3);
                    draw_string_centered(renderer, label, x + icon_size / 2, icon_y + (icon_size - 16) / 2, 1, UITheme::TEXT_PRIMARY);
                }
            }
        }

        // Draw center focus frame over switcher carousel
        SDL_Rect center_card_rect = { center_x - icon_size / 2 - 2, icon_y - 2, icon_size + 4, icon_size + 4 };
        SDL_Color border_c = (c_menuSelectedIndex == 0) ? UITheme::ACCENT_GOLD : UITheme::ACCENT_CYAN;
        ui_draw_rounded_border(renderer, center_card_rect, 8, border_c);
        SDL_Rect inner_b = { center_card_rect.x + 1, center_card_rect.y + 1, center_card_rect.w - 2, center_card_rect.h - 2 };
        ui_draw_rounded_border(renderer, inner_b, 7, border_c);

        SDL_RenderSetClipRect(renderer, NULL);

        // Selected Session Name Badge (Positioned comfortably between tray and first row)
        if (c_menuSelectedIndex == 0) {
            int badge_y = (int)(140 + anim_window_offset_y + 0.5f);
            std::string name_str = "";
            if (c_switcherIndex == 0) {
                name_str = "THÊM GAME MỚI (+)";
            } else {
                int sess_idx = c_switcherIndex - 1;
                if (sess_idx >= 0 && sess_idx < (int)c_sessionNames.size()) {
                    name_str = c_sessionNames[sess_idx];
                }
            }
            if (!name_str.empty()) {
                int tw = get_string_width(renderer, name_str, 1);
                SDL_Rect badge_rect = { 320 - tw / 2 - 8, badge_y - 2, tw + 16, 20 };
                ui_draw_rounded_box(renderer, badge_rect, 4, SDL_Color{ 16, 24, 38, 240 });
                ui_draw_rounded_border(renderer, badge_rect, 4, SDL_Color{ 40, 60, 90, 255 });
                draw_string_centered(renderer, name_str, 320, badge_y, 1, UITheme::ACCENT_CYAN);
            }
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

        SDL_Rect list_clip = { 38, (int)(164 + anim_window_offset_y + 0.5f), 564, 250 };
        SDL_RenderSetClipRect(renderer, &list_clip);

        // Smooth selection bar
        if (anim_menu_alpha > 0.02f && c_menuSelectedIndex >= 1) {
            int sel_bar_y = (int)(168 + (c_menuSelectedIndex - 1) * row_height - anim_main_menu_scroll + anim_window_offset_y + 0.5f);
            ui_draw_selection_bar(renderer, 44, sel_bar_y, 542, card_height);
        }

        for (int i = 1; i <= 6; i++) {
            int y = (int)(168 + (i - 1) * row_height - anim_main_menu_scroll + anim_window_offset_y + 0.5f);
            bool is_sel = (i == c_menuSelectedIndex);
            std::string val_or_desc = items[i].is_arrow ? items[i].desc : items[i].value;
            ui_draw_menu_row(renderer, 44, y, 542, card_height, items[i].label, val_or_desc, opt_x, is_sel, items[i].is_toggle, items[i].toggle_state, items[i].is_arrow, false);
        }

        SDL_RenderSetClipRect(renderer, NULL);

        // Modern Keycap Footer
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

        struct SubMenuItem {
            std::string label;
            std::string value;
            bool is_toggle;
            bool toggle_state;
        };

        SubMenuItem items[] = {
            // Group 1: Hiển thị (0..3)
            { "Độ phân giải", resolution_str, false, false },
            { "Xoay màn hình", rotation_str, false, false },
            { "Mượt hình ảnh", "", true, c_scaleQuality == 1 },
            { "Hiển thị FPS", showfps_str, false, false },

            // Group 2: Điều khiển (4..7)
            { "Loại phím di chuyển", (c_dpadMode == 1 ? "Phím số 2 4 6 8" : "Phím điều hướng"), false, false },
            { "Loại phím OK", (c_okKeyMode == 1 ? "Phím số 5" : "Phím giữa"), false, false },
            { "Thiết lập bàn phím", "[Nhấn A / Start]", false, false },
            { "Hiển thị mã phím", "", true, c_showKey }
        };

        int opt_x = 280;
        int card_height = 34;

        SDL_Rect view_clip = { 38, (int)(54 + anim_window_offset_y + 0.5f), 564, 360 };
        SDL_RenderSetClipRect(renderer, &view_clip);

        // Header 1: HIỂN THỊ
        int h1_y = (int)(56 + 6 - anim_settings_scroll + anim_window_offset_y + 0.5f);
        draw_string(renderer, "HIỂN THỊ", 50, h1_y, 1, UITheme::ACCENT_CYAN);
        int h1_tw = get_string_width(renderer, "HIỂN THỊ", 1);
        SDL_SetRenderDrawColor(renderer, 35, 52, 75, 255);
        SDL_RenderDrawLine(renderer, 50 + h1_tw + 12, h1_y + 8, 582, h1_y + 8);

        // Header 2: ĐIỀU KHIỂN
        int h2_y = (int)(56 + 190 - anim_settings_scroll + anim_window_offset_y + 0.5f);
        draw_string(renderer, "ĐIỀU KHIỂN", 50, h2_y, 1, UITheme::ACCENT_GOLD);
        int h2_tw = get_string_width(renderer, "ĐIỀU KHIỂN", 1);
        SDL_SetRenderDrawColor(renderer, 65, 54, 30, 255);
        SDL_RenderDrawLine(renderer, 50 + h2_tw + 12, h2_y + 8, 582, h2_y + 8);

        // Smooth selection bar
        int sel_bar_y = (int)(56 + get_settings_raw_y(c_submenuSettingsIndex) - anim_settings_scroll + anim_window_offset_y + 0.5f);
        ui_draw_selection_bar(renderer, 44, sel_bar_y, 542, card_height);

        for (int i = 0; i < 8; i++) {
            int y = (int)(56 + get_settings_raw_y(i) - anim_settings_scroll + anim_window_offset_y + 0.5f);
            bool is_sel = (i == c_submenuSettingsIndex);
            ui_draw_menu_row(renderer, 44, y, 542, card_height, items[i].label, items[i].value, opt_x, is_sel, items[i].is_toggle, items[i].toggle_state, false, false);
        }

        // Scrollbar indicator
        ui_draw_scrollbar(renderer, 592, (int)(56 + anim_window_offset_y + 0.5f), 356, 364, 356, anim_settings_scroll);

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
            { "Tạo file lưu", "Lưu dữ liệu game hiện tại", true },
            { "Đọc file lưu", "Khôi phục dữ liệu game đã lưu", true },
            { "Xóa dữ liệu", "Xóa dữ liệu game hiện tại", true }
        };

        int start_y = 100;
        int row_height = 64;
        int opt_x = 280;

        // Smooth selection bar
        int sel_bar_y = (int)(anim_rms_y + anim_window_offset_y + 0.5f);
        ui_draw_selection_bar(renderer, 44, sel_bar_y, 552, row_height - 8);

        for (int i = 0; i < 3; i++) {
            int y = (int)(start_y + i * row_height + anim_window_offset_y + 0.5f);
            bool is_sel = (i == c_submenuRmsIndex);
            ui_draw_menu_row(renderer, 44, y, 552, row_height - 8, items[i].label, items[i].desc, opt_x, is_sel, false, false, items[i].is_arrow, false);
        }

        int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
        ui_draw_keycap_hint(renderer, "A", "Chọn", 140, footer_y);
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

                // File name (timestamp)
                std::string fname = c_rmsFilesList[i];
                std::string disp_name = fname;
                if (disp_name.length() > 4 && disp_name.substr(disp_name.length() - 4) == ".rms") {
                    disp_name = disp_name.substr(0, disp_name.length() - 4);
                }

                SDL_Color name_col = is_sel ? UITheme::ACCENT_CYAN : UITheme::TEXT_PRIMARY;
                draw_string(renderer, disp_name, 68, item_y + 18, 1, name_col);

                // Right aligned index / format badge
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

            draw_string_centered(renderer, "NHẬP GIÁ TRỊ CẦN TÌM TRONG GAME", 320, first_box.y + 40, 1, UITheme::ACCENT_GOLD);

            SDL_Rect val_card = { 160, first_box.y + 90, 320, 68 };
            ui_draw_rounded_box(renderer, val_card, 8, SDL_Color{ 24, 38, 56, 255 });
            ui_draw_rounded_border(renderer, val_card, 8, UITheme::ACCENT_CYAN);
            std::string val_str = "< " + std::to_string(c_cheatTargetValue) + " >";
            draw_string_centered(renderer, val_str, 320, val_card.y + 24, 1, UITheme::ACCENT_CYAN);

            std::string info_str = "Tổng số biến hoạt động (RAM + JAR): " + std::to_string(c_cheatTotalMemoryFields);
            draw_string_centered(renderer, info_str, 320, first_box.y + 190, 1, UITheme::TEXT_PRIMARY);

            std::string guide_str = "Nhấn [A] để bắt đầu quét và lọc ra danh sách ứng viên";
            draw_string_centered(renderer, guide_str, 320, first_box.y + 225, 1, UITheme::TEXT_SECONDARY);

            std::string sub_hint = "Hỗ trợ: Biến màn hình, đối tượng đang chạy, mảng stats, biến tĩnh";
            draw_string_centered(renderer, sub_hint, 320, first_box.y + 258, 1, UITheme::TEXT_MUTED);

            // In-menu toast notification
            if (SDL_GetTicks() < c_cheatToastTime && !c_cheatToastMsg.empty()) {
                SDL_Rect toast_rect = { 140, (int)(368 + anim_window_offset_y + 0.5f), 360, 32 };
                ui_draw_rounded_box(renderer, toast_rect, 6, SDL_Color{ 10, 40, 30, 240 });
                ui_draw_rounded_border(renderer, toast_rect, 6, UITheme::ACCENT_GREEN);
                draw_string_centered(renderer, c_cheatToastMsg, 320, (int)(376 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_GREEN);
            }

            int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
            ui_draw_keycap_hint(renderer, "Trái/Phải", "±1", 40, footer_y);
            ui_draw_keycap_hint(renderer, "L1/R1", "±100", 195, footer_y);
            ui_draw_keycap_hint(renderer, "A", "Bắt đầu quét", 345, footer_y, UITheme::ACCENT_CYAN);
            ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
        } else {
            // Filter / Action status banner
            SDL_Rect filter_bar = { 44, (int)(46 + anim_window_offset_y + 0.5f), 552, 34 };
            if (c_cheatFilterEditing) {
                ui_draw_rounded_box(renderer, filter_bar, 6, SDL_Color{ 38, 34, 16, 255 });
                ui_draw_rounded_border(renderer, filter_bar, 6, UITheme::ACCENT_GOLD);
                std::string flabel = "LỌC TIẾP (LẦN " + std::to_string(c_cheatScanCount + 1) + "):";
                draw_string(renderer, flabel, filter_bar.x + 14, filter_bar.y + 9, 1, UITheme::ACCENT_GOLD);
                int flabel_w = get_string_width(renderer, flabel, 1);
                std::string fval_str = "< " + std::to_string(c_cheatTargetValue) + " >";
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
                ui_draw_keycap_hint(renderer, "Trái/Phải", "±1", 40, footer_y);
                ui_draw_keycap_hint(renderer, "L1/R1", "±100", 195, footer_y);
                ui_draw_keycap_hint(renderer, "A", "Quét", 365, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "B", "Hủy", 495, footer_y, UITheme::ACCENT_RED);
            } else if (c_cheatSelectedIndex < 0) {
                ui_draw_keycap_hint(renderer, "Trái/Phải", "Chọn nút", 40, footer_y);
                ui_draw_keycap_hint(renderer, "A", "Thực hiện", 210, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "Xuống", "Danh sách", 365, footer_y);
                ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
            } else {
                ui_draw_keycap_hint(renderer, "A", "Áp dụng", 35, footer_y, UITheme::ACCENT_CYAN);
                ui_draw_keycap_hint(renderer, "Trái/Phải", "±1", 160, footer_y);
                ui_draw_keycap_hint(renderer, "L1/R1", "±100", 270, footer_y);
                ui_draw_keycap_hint(renderer, "Lên", "Nút quét", 380, footer_y, UITheme::ACCENT_GOLD);
                ui_draw_keycap_hint(renderer, "B", "Trở lại", 495, footer_y);
            }
        }
    }

    draw_confirm_dialog(renderer);
}

void draw_new_game_menu_ui(SDL_Renderer* renderer) {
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
        
        // Active Session Badge Indicator
        bool is_running = false;
        for (const auto& sess_name : c_sessionNames) {
            if (sess_name == new_game_names[i]) {
                is_running = true;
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

        if (is_running) {
            ui_draw_running_badge(renderer, x, y, icon_size, icon_size);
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

        draw_string(renderer, cached_idx_str, cached_idx_x, (int)(374 + anim_window_offset_y + 0.5f), 1, UITheme::TEXT_MUTED);
        draw_string(renderer, cached_disp_name, 56, (int)(374 + anim_window_offset_y + 0.5f), 1, UITheme::ACCENT_CYAN);
    }

    // Keycap Footer
    int footer_y = (int)(426 + anim_window_offset_y + 0.5f);
    ui_draw_keycap_hint(renderer, "A", "Chạy", 60, footer_y, UITheme::ACCENT_CYAN);
    ui_draw_keycap_hint(renderer, "X", "Xóa", 200, footer_y, UITheme::ACCENT_RED);
    ui_draw_keycap_hint(renderer, "Y", "Chuyển", 340, footer_y, UITheme::ACCENT_CYAN);
    ui_draw_keycap_hint(renderer, "B", "Thoát", 480, footer_y, UITheme::ACCENT_CYAN);

    draw_confirm_dialog(renderer);
    draw_move_game_dialog(renderer);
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

	// Drop shadow / outline (Black)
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

	// Inner crosshair (Green when pressed/clicking, Red when idle)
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

void update_crosshair()
{
	uint32_t now = SDL_GetTicks();
	float dt = (last_crosshair_tick == 0) ? 0.016f : (now - last_crosshair_tick) / 1000.0f;
	if (dt > 0.1f) dt = 0.1f;
	last_crosshair_tick = now;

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
		crosshair_visible = true;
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
	} else {
		if (crosshair_visible && !touch_pressed && (now - last_crosshair_activity_time > 5000)) {
			crosshair_visible = false;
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
					if (!c_cheatCandidates.empty()) {
						c_cheatCandidates[c_cheatSelectedIndex].value += 100;
					}
				} else if (strcmp(cmd, "cheat_apply") == 0) {
					if (!c_cheatCandidates.empty()) {
						apply_cheat_field(c_cheatSelectedIndex);
					}
				} else if (strcmp(cmd, "menu_new_games") == 0) {
					open_menu();
					new_game_menu_active = true;
					request_scan_new_games = true;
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

	if (access("/tmp/freej2me_screenshot_trigger", F_OK) == 0) {
		if (menu_active) {
			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
			SDL_RenderClear(renderer);
			if (new_game_menu_active) {
				draw_new_game_menu_ui(renderer);
			} else {
				draw_menu_ui(renderer);
			}
			SDL_RenderPresent(renderer);
		}

		int w = display_width > 0 ? display_width : 640;
		int h = display_height > 0 ? display_height : 480;
		SDL_Surface* sshot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
		if (sshot) {
			SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, sshot->pixels, sshot->pitch);
			SDL_SaveBMP(sshot, "/tmp/freej2me_screenshot.bmp");
			SDL_FreeSurface(sshot);
			printf("[SCREENSHOT] Saved /tmp/freej2me_screenshot.bmp (%dx%d, menu_active=%d)\n", w, h, menu_active ? 1 : 0);
			fflush(stdout);
		}
		remove("/tmp/freej2me_screenshot_trigger");
	}
}

void drawFrame(unsigned char *frame, SDL_Texture *mTexture,size_t pitch, SDL_Rect *dest, int interFrame = 16)
{
	last_time = SDL_GetTicks();

	float target_shift = (vk_active && !vk_is_form_textbox) ? ((display_height > 0 ? display_height : 480) / 4.0f) : 0.0f;
	anim_vk_shift_y += (target_shift - anim_vk_shift_y) * 0.35f;
	if (fabs(target_shift - anim_vk_shift_y) < 0.5f) {
		anim_vk_shift_y = target_shift;
	}

	SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
	SDL_RenderClear(mRenderer);
	SDL_UpdateTexture(mTexture, NULL, frame, pitch);

	SDL_Rect actual_dest = dest ? *dest : SDL_Rect{0, 0, display_width, display_height};
	actual_dest.y -= (int)anim_vk_shift_y;

	SDL_RenderCopy(mRenderer, mTexture, NULL, &actual_dest);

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
			if (bmp) {
				break;
			}
		}
	}

	if (bmp) {
		SDL_Texture* loading_tex = SDL_CreateTextureFromSurface(renderer, bmp);
		SDL_FreeSurface(bmp);
		if (loading_tex) {
			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
			SDL_RenderClear(renderer);
			SDL_RenderCopy(renderer, loading_tex, NULL, NULL);
			SDL_RenderPresent(renderer);
			SDL_DestroyTexture(loading_tex);
			return;
		}
	}

	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_RenderClear(renderer);
	SDL_RenderPresent(renderer);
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

	if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) 
	{
		std::string err = std::string("SDL initialization failed: ") + SDL_GetError();
		std::cout << err << std::endl;
		log_sdl_crash("SDL_Init Failed", err.c_str());
		exit(0);
	}
	
	if(SDL_NumJoysticks() > 0)
	{
		g_joystick = SDL_JoystickOpen(0);
		if(g_joystick)
		{
			std::cout << "Opened Joystick: " << SDL_JoystickName(g_joystick) << std::endl;
		}
	}
	initButtonStates();

	display_width = g_config.screen_width;
	display_height = g_config.screen_height;
	rotate = g_config.default_rotation;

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
	
	show_loading_screen(mRenderer);
}

void startStreaming()
{
	size_t pitch = source_width * sizeof(char) * BYTES;
	SDL_Rect dest = getDestinationRect(source_width, source_height);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
	mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
	
	size_t num_chars = source_width * source_height * BYTES;
	unsigned char* frame = new unsigned char[num_chars];
	unsigned char header[8];
	bool menu_was_active = false;
	
	while (capturing)
	{
		vk_poll_state();

		if (request_scan_new_games) {
			scan_new_games(mRenderer);
			request_scan_new_games = false;
			
			int target_idx = 0;
			std::string search_name = last_selected_game_name;
			if (search_name.empty() && c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionNames.size()) {
				search_name = c_sessionNames[c_sessionIndex];
			}
			if (!search_name.empty()) {
				for (int i = 0; i < (int)new_game_names.size(); i++) {
					if (new_game_names[i] == search_name) {
						target_idx = i;
						break;
					}
				}
			}
			if (target_idx < 0 || target_idx >= (int)new_game_files.size()) {
				target_idx = 0;
			}
			selected_new_game_idx = target_idx;
			new_game_menu_active = true;
			anim_grid_col = (float)(selected_new_game_idx % 6);
			anim_grid_row = (float)(selected_new_game_idx / 6);
			anim_grid_scroll = (anim_grid_row >= 3.0f) ? (anim_grid_row - 2.0f) : 0.0f;
			anim_window_offset_y = -10.0f;
		}
		if (request_apply_menu) {
			apply_and_close_menu();
			request_apply_menu = false;
		}
		if (request_cancel_menu) {
			cancel_and_close_menu();
			request_cancel_menu = false;
		}
		if (request_back_to_main_menu) {
			new_game_menu_active = false;
			request_back_to_main_menu = false;
			anim_window_offset_y = 8.0f;
		}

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

			// Window offset animation
			anim_window_offset_y = ui_lerp(anim_window_offset_y, 0.0f, 22.0f, dt);

			// Switcher carousel lerp
			anim_switcher_x = ui_lerp(anim_switcher_x, (float)c_switcherIndex, 20.0f, dt);

			// Main menu row lerp
			anim_main_menu_scroll = 0.0f;
			float target_menu_y = (c_menuSelectedIndex >= 1) ? (168.0f + (c_menuSelectedIndex - 1) * 38.0f) : 168.0f;
			float target_menu_alpha = (c_menuSelectedIndex >= 1) ? 1.0f : 0.0f;
			anim_menu_y = ui_lerp(anim_menu_y, target_menu_y, 25.0f, dt);
			anim_menu_alpha = ui_lerp(anim_menu_alpha, target_menu_alpha, 25.0f, dt);

			// Settings submenu scroll lerp
			float item_center = get_settings_raw_y(c_submenuSettingsIndex) + 17.0f;
			float target_settings_scroll = item_center - 180.0f;
			if (target_settings_scroll < 0.0f) target_settings_scroll = 0.0f;
			if (target_settings_scroll > 20.0f) target_settings_scroll = 20.0f;
			anim_settings_scroll = ui_lerp(anim_settings_scroll, target_settings_scroll, 18.0f, dt);

			// Submenu RMS lerp
			float target_rms_y = 100.0f + c_submenuRmsIndex * 64.0f;
			anim_rms_y = ui_lerp(anim_rms_y, target_rms_y, 25.0f, dt);

			// RMS list scroll lerp
			float target_rms_scroll = (selected_rms_file_idx >= 6) ? (float)(selected_rms_file_idx - 5) : 0.0f;
			anim_rms_list_scroll = ui_lerp(anim_rms_list_scroll, target_rms_scroll, 18.0f, dt);

			// Cheat list scroll lerp
			float target_cheat_scroll = (c_cheatSelectedIndex >= 6) ? (float)(c_cheatSelectedIndex - 5) : 0.0f;
			anim_cheat_scroll = ui_lerp(anim_cheat_scroll, target_cheat_scroll, 18.0f, dt);

			// New game grid lerp
			int num_cols = 6;
			int sel_col = (new_game_files.size() > 0) ? (selected_new_game_idx % num_cols) : 0;
			int sel_row = (new_game_files.size() > 0) ? (selected_new_game_idx / num_cols) : 0;
			float target_scroll = (sel_row >= 3) ? (float)(sel_row - 2) : 0.0f;
			anim_grid_col = ui_lerp(anim_grid_col, (float)sel_col, 25.0f, dt);
			anim_grid_row = ui_lerp(anim_grid_row, (float)sel_row, 25.0f, dt);
			anim_grid_scroll = ui_lerp(anim_grid_scroll, target_scroll, 18.0f, dt);

			pthread_mutex_lock(&g_ui_mutex);
			SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
			SDL_RenderClear(mRenderer);
			if (new_game_menu_active) {
				draw_new_game_menu_ui(mRenderer);
			} else {
				draw_menu_ui(mRenderer);
			}
			SDL_RenderPresent(mRenderer);
			check_screenshot_trigger(mRenderer);
			pthread_mutex_unlock(&g_ui_mutex);
			SDL_Delay(16);
			menu_was_active = true;
			continue;
		}

		if (menu_was_active) {
			menu_was_active = false;
			if (frame != nullptr && mTexture != nullptr) {
				drawFrame(frame, mTexture, pitch, &dest);
			}
		}

		update_crosshair();

		int header_state = readFrameHeaderSync(header, 16);
		if (header_state == 0) {
			if ((crosshair_visible || vk_active || anim_vk_shift_y > 0.5f) && frame != nullptr) {
				drawFrame(frame, mTexture, pitch, &dest);
			}
			continue;
		}
		if (header_state == -1) {
			if (!sendQuitEvent()) {
				break;
			}
		}

		if (header[0] == 0x55 && header[1] == (unsigned char)0xAA) {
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

				cursor_x = source_width / 2.0f;
				cursor_y = source_height / 2.0f;

				if (mTexture) {
					SDL_DestroyTexture(mTexture);
				}
				SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
				mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
				pitch = source_width * sizeof(char) * BYTES;
				dest = getDestinationRect(source_width, source_height);

				delete[] frame;
				num_chars = source_width * source_height * BYTES;
				frame = new unsigned char[num_chars];
				SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
				SDL_RenderClear(mRenderer);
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

	if(g_joystick)
	{
		SDL_JoystickClose(g_joystick);
	}
	SDL_DestroyTexture(mTexture);
	SDL_DestroyRenderer(mRenderer);
    SDL_DestroyWindow(mWindow);
	delete[] frame;
}

void updateMouse(int direct)
{
	crosshair_visible = true;
	last_crosshair_activity_time = SDL_GetTicks();
	switch(direct)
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

void *startCapturing(void *args)
{
	int mod=0;
	int ignore=0;
	int key=0;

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
							SDL_Event sub_event = event;
							sub_event.type = now_pressed ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
							sub_event.jbutton.button = btn;
							sub_event.jbutton.state = now_pressed ? SDL_PRESSED : SDL_RELEASED;
							
							j_btn = btn;
							joyButtons[btn].isPressed = now_pressed;

							key = btn;

							if (menu_active) {
								if (sub_event.type == SDL_JOYBUTTONDOWN) {
									Uint32 now_ticks = SDL_GetTicks();
									if (now_ticks - last_menu_input_time >= 130) {
										last_menu_input_time = now_ticks;
										if (confirm_dialog_type != CONFIRM_NONE) {
											if (key == M_B || key == M_select) confirm_dialog_type = CONFIRM_NONE;
										} else if (move_game_dialog_active) {
											if (key == M_UP) selected_folder_idx = std::max(0, selected_folder_idx - 1);
											else if (key == M_DOWN) selected_folder_idx = std::min((int)move_dialog_items.size() - 1, selected_folder_idx + 1);
										} else if (new_game_menu_active) {
											int num_cols = 6;
											if (key == M_UP) selected_new_game_idx = std::max(0, selected_new_game_idx - num_cols);
											else if (key == M_DOWN) selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + num_cols);
											else if (key == M_LEFT) selected_new_game_idx = std::max(0, selected_new_game_idx - 1);
											else if (key == M_RIGHT) selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + 1);
										} else {
											if (c_menuLevel == MENU_LEVEL_MAIN) {
												if (key == M_UP) c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 7) % 7;
												else if (key == M_DOWN) c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 7;
												else if (key == M_LEFT) handle_menu_change(false);
												else if (key == M_RIGHT) handle_menu_change(true);
											} else if (c_menuLevel == MENU_LEVEL_SETTINGS) {
												if (key == M_UP) c_submenuSettingsIndex = (c_submenuSettingsIndex - 1 + 8) % 8;
												else if (key == M_DOWN) c_submenuSettingsIndex = (c_submenuSettingsIndex + 1) % 8;
												else if (key == M_LEFT) handle_menu_change(false);
												else if (key == M_RIGHT) handle_menu_change(true);
											} else if (c_menuLevel == MENU_LEVEL_RMS) {
												if (key == M_UP) c_submenuRmsIndex = (c_submenuRmsIndex - 1 + 3) % 3;
												else if (key == M_DOWN) c_submenuRmsIndex = (c_submenuRmsIndex + 1) % 3;
												else if (key == M_LEFT) handle_menu_change(false);
												else if (key == M_RIGHT) handle_menu_change(true);
											} else if (c_menuLevel == MENU_LEVEL_RMS_LIST) {
												if (key == M_UP) selected_rms_file_idx = std::max(0, selected_rms_file_idx - 1);
												else if (key == M_DOWN) selected_rms_file_idx = std::min((int)c_rmsFilesList.size() - 1, selected_rms_file_idx + 1);
											} else if (c_menuLevel == MENU_LEVEL_CHEAT) {
												if (c_cheatScanCount == 0 || c_cheatFilterEditing) {
													if (key == M_LEFT) c_cheatTargetValue -= 1;
													else if (key == M_RIGHT) c_cheatTargetValue += 1;
												} else if (c_cheatSelectedIndex < 0) {
													if (key == M_LEFT) c_cheatSelectedIndex = -2;
													else if (key == M_RIGHT) c_cheatSelectedIndex = -1;
													else if (key == M_DOWN && !c_cheatCandidates.empty()) c_cheatSelectedIndex = 0;
												} else {
													if (key == M_UP) {
														if (c_cheatSelectedIndex == 0) c_cheatSelectedIndex = -2;
														else c_cheatSelectedIndex = std::max(0, c_cheatSelectedIndex - 1);
													}
													else if (key == M_DOWN && !c_cheatCandidates.empty()) c_cheatSelectedIndex = std::min((int)c_cheatCandidates.size() - 1, c_cheatSelectedIndex + 1);
													else if (key == M_LEFT) handle_menu_change(false);
													else if (key == M_RIGHT) handle_menu_change(true);
												}
											}
										}
									}
								}
							} else if (vk_active) {
								if (sub_event.type == SDL_JOYBUTTONDOWN) {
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
					if(event.jbutton.button>=M_UP && event.jbutton.button<=M_RIGHT)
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

					if (menu_active) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							Uint32 now_ticks = SDL_GetTicks();
							if (now_ticks - last_menu_input_time < 130) {
								break;
							}
							last_menu_input_time = now_ticks;

							if (confirm_dialog_type != CONFIRM_NONE) {
								if (key == M_A || key == M_start) {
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
											orig_sessionPresetRotations = c_sessionPresetRotations;
											orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
											orig_sessionSpeeds = c_sessionSpeeds;
											orig_sessionResolutions = c_sessionResolutions;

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
												request_scan_new_games = true;
											}
											write_freej2me_state();
										}
									} else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
										execute_delete_game();
									} else if (confirm_dialog_type == CONFIRM_EXIT_APP) {
										capturing = false;
										sendQuitEvent();
										log_session_event("SYS_EXIT", "User", "Exited emulator via confirmation dialog.");
										exit(0);
									} else if (confirm_dialog_type == CONFIRM_CLEAR_RMS) {
										sendCommandToJava(0x15, 0);
										confirm_dialog_type = CONFIRM_NONE;
										apply_and_close_menu();
									} else if (confirm_dialog_type == CONFIRM_DELETE_RMS_FILE) {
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
										std::string target_file = root + "/.rms/" + game_name + "/" + confirm_target_name;
										remove(target_file.c_str());
										log_session_event("RMS_DELETE", "User", "Deleted RMS backup file: %s", target_file.c_str());
										scan_rms_backup_files();
										if (selected_rms_file_idx >= (int)c_rmsFilesList.size()) {
											selected_rms_file_idx = std::max(0, (int)c_rmsFilesList.size() - 1);
										}
										confirm_dialog_type = CONFIRM_NONE;
									}
									confirm_dialog_type = CONFIRM_NONE;
								} else if (key == M_B || key == M_select) {
									confirm_dialog_type = CONFIRM_NONE;
								}
							} else if (move_game_dialog_active) {
								if (key == M_UP) {
									selected_folder_idx = std::max(0, selected_folder_idx - 1);
								} else if (key == M_DOWN) {
									selected_folder_idx = std::min((int)move_dialog_items.size() - 1, selected_folder_idx + 1);
								} else if (key == M_A || key == M_start) {
									execute_move_game();
								} else if (key == M_B || key == M_select) {
									move_game_dialog_active = false;
								}
							} else if (new_game_menu_active) {
								int num_cols = 6;
								if (key == M_UP) {
									selected_new_game_idx = std::max(0, selected_new_game_idx - num_cols);
								} else if (key == M_DOWN) {
									selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + num_cols);
								} else if (key == M_LEFT) {
									selected_new_game_idx = std::max(0, selected_new_game_idx - 1);
								} else if (key == M_RIGHT) {
									selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + 1);
								} else if (key == M_A || key == M_start) {
									if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
										std::string target_name = new_game_names[selected_new_game_idx];
										last_selected_game_name = target_name;
										bool found_sess = false;
										for (size_t s = 0; s < c_sessionNames.size(); s++) {
											if (c_sessionNames[s] == target_name) {
												found_sess = true;
												c_sessionIndex = (int)s;
												c_switcherIndex = (int)s + 1;
												log_session_event("GAME_SWITCH", "User", "Game '%s' already open in session %d, switched to it", target_name.c_str(), (int)s);
												break;
											}
										}
										if (!found_sess) {
											c_sessionNames.push_back(target_name);
											c_sessionTextures.push_back(nullptr);
											c_sessionSpeeds.push_back(1.0f);
											c_sessionResolutions.push_back("240x320");
											std::vector<int> rots(NUM_RESOLUTION_PRESETS, 0);
											std::vector<int> sqs(NUM_RESOLUTION_PRESETS, 0);
											c_sessionPresetRotations.push_back(rots);
											c_sessionPresetScaleQualities.push_back(sqs);
											c_sessionCount = (int)c_sessionNames.size();
											c_sessionIndex = c_sessionCount - 1;
											c_switcherIndex = c_sessionCount;

											orig_sessionPresetRotations = c_sessionPresetRotations;
											orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
											orig_sessionSpeeds = c_sessionSpeeds;
											orig_sessionResolutions = c_sessionResolutions;
											orig_sessionIndex = c_sessionIndex;

											std::string src_dir = c_rootPath;
											if (src_dir.empty()) src_dir = "/mnt/mmc/ROMS/J2ME";
											while (src_dir.length() > 1 && (src_dir.back() == '/' || src_dir.back() == '\\')) {
												src_dir.pop_back();
											}
											std::string full_path = src_dir + "/" + new_game_files[selected_new_game_idx];
											FILE* ft = fopen("/tmp/freej2me_target_jar", "w");
											if (ft) {
												fprintf(ft, "%s\n", full_path.c_str());
												fclose(ft);
											}

											log_session_event("GAME_START", "User", "Launching game '%s' from ROMs menu (Path: %s)", target_name.c_str(), full_path.c_str());
											sendCommandToJava(0x0C, selected_new_game_idx);
											pthread_mutex_lock(&g_ui_mutex);
											menu_active = false;
											new_game_menu_active = false;
											c_menuLevel = MENU_LEVEL_MAIN;
											free_session_icons();
											free_new_game_textures();
											pthread_mutex_unlock(&g_ui_mutex);
											hotkey_pressed = false;
											int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
											sendKey(select_key, false);
											sendCommandToJava(0x02, 0);
										} else {
											sendCommandToJava(0x08, c_sessionIndex);
											new_game_menu_active = false;
											request_apply_menu = true;
										}
									}
								} else if (key == M_X) {
									if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
										confirm_dialog_type = CONFIRM_DELETE_GAME;
										confirm_target_idx = selected_new_game_idx;
										confirm_target_name = new_game_names[selected_new_game_idx];
										confirm_selected_option = 1;
									}
								} else if (key == M_Y) {
									if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
										open_move_game_dialog(selected_new_game_idx);
									}
								} else if (key == M_select || key == M_B) {
									if (c_sessionCount == 0) {
										capturing = false;
										sendQuitEvent();
										exit(0);
									} else {
										request_back_to_main_menu = true;
									}
								}
							} else {
								if (c_menuLevel == MENU_LEVEL_MAIN) {
									if (key == M_UP) {
										c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 7) % 7;
									} else if (key == M_DOWN) {
										c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 7;
									} else if (key == M_LEFT) {
										handle_menu_change(false);
									} else if (key == M_RIGHT) {
										handle_menu_change(true);
									} else if (key == M_start) {
										if (c_menuSelectedIndex == 6) {
											confirm_dialog_type = CONFIRM_EXIT_APP;
											confirm_selected_option = 1;
										} else {
											request_apply_menu = true;
										}
									} else if (key == M_A) {
										if (c_menuSelectedIndex == 0) {
											if (c_switcherIndex == 0) {
												request_scan_new_games = true;
											} else {
												request_apply_menu = true;
											}
										} else if (c_menuSelectedIndex == 2) {
											c_runInBackground = !c_runInBackground;
										} else if (c_menuSelectedIndex == 3) {
											c_menuLevel = MENU_LEVEL_SETTINGS;
											c_submenuSettingsIndex = 0;
											anim_settings_scroll = 0.0f;
											anim_window_offset_y = -8.0f;
										} else if (c_menuSelectedIndex == 4) {
											c_menuLevel = MENU_LEVEL_RMS;
											c_submenuRmsIndex = 0;
											anim_rms_y = 100.0f;
											anim_window_offset_y = -8.0f;
										} else if (c_menuSelectedIndex == 5) {
											load_cheat_fields();
											c_menuLevel = MENU_LEVEL_CHEAT;
											anim_window_offset_y = -8.0f;
										} else if (c_menuSelectedIndex == 6) {
											confirm_dialog_type = CONFIRM_EXIT_APP;
											confirm_selected_option = 1;
										}
									} else if (key == M_X) {
										if (c_menuSelectedIndex == 0 && c_switcherIndex > 0) {
											int sess_idx = c_switcherIndex - 1;
											if (sess_idx >= 0 && sess_idx < (int)c_sessionNames.size()) {
												confirm_dialog_type = CONFIRM_CLOSE_GAME;
												confirm_target_idx = sess_idx;
												confirm_target_name = c_sessionNames[sess_idx];
												confirm_selected_option = 1;
											}
										}
									} else if (key == M_select || key == M_B) {
										request_cancel_menu = true;
									}
								} else if (c_menuLevel == MENU_LEVEL_SETTINGS) {
									if (key == M_UP) {
										c_submenuSettingsIndex = (c_submenuSettingsIndex - 1 + 8) % 8;
									} else if (key == M_DOWN) {
										c_submenuSettingsIndex = (c_submenuSettingsIndex + 1) % 8;
									} else if (key == M_LEFT) {
										handle_menu_change(false);
									} else if (key == M_RIGHT) {
										handle_menu_change(true);
									} else if (key == M_A) {
										if (c_submenuSettingsIndex == 2) {
											c_scaleQuality = 1 - c_scaleQuality;
										} else if (c_submenuSettingsIndex == 4 || c_submenuSettingsIndex == 5) {
											handle_menu_change(true);
										} else if (c_submenuSettingsIndex == 6) {
											request_apply_menu = true;
											sendCommandToJava(0x0A, 0);
										} else if (c_submenuSettingsIndex == 7) {
											c_showKey = !c_showKey;
										} else {
											handle_menu_change(true);
										}
									} else if (key == M_start) {
										if (c_submenuSettingsIndex == 6) {
											request_apply_menu = true;
											sendCommandToJava(0x0A, 0);
										} else {
											request_apply_menu = true;
										}
									} else if (key == M_select || key == M_B) {
										c_menuLevel = MENU_LEVEL_MAIN;
										anim_window_offset_y = 8.0f;
									}
								} else if (c_menuLevel == MENU_LEVEL_RMS) {
									if (key == M_UP) {
										c_submenuRmsIndex = (c_submenuRmsIndex - 1 + 3) % 3;
									} else if (key == M_DOWN) {
										c_submenuRmsIndex = (c_submenuRmsIndex + 1) % 3;
									} else if (key == M_LEFT) {
										handle_menu_change(false);
									} else if (key == M_RIGHT) {
										handle_menu_change(true);
									} else if (key == M_A) {
										if (c_submenuRmsIndex == 0) {
											sendCommandToJava(0x13, 0);
											apply_and_close_menu();
										} else if (c_submenuRmsIndex == 1) {
											scan_rms_backup_files();
											c_menuLevel = MENU_LEVEL_RMS_LIST;
											selected_rms_file_idx = 0;
											anim_rms_list_scroll = 0.0f;
											anim_window_offset_y = -8.0f;
										} else if (c_submenuRmsIndex == 2) {
											confirm_dialog_type = CONFIRM_CLEAR_RMS;
											confirm_selected_option = 1;
										}
									} else if (key == M_select || key == M_B) {
										c_menuLevel = MENU_LEVEL_MAIN;
										anim_window_offset_y = 8.0f;
									}
								} else if (c_menuLevel == MENU_LEVEL_RMS_LIST) {
									if (key == M_UP) {
										selected_rms_file_idx = std::max(0, selected_rms_file_idx - 1);
									} else if (key == M_DOWN) {
										selected_rms_file_idx = std::min((int)c_rmsFilesList.size() - 1, selected_rms_file_idx + 1);
									} else if (key == M_A || key == M_start) {
										if (!c_rmsFilesList.empty() && selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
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
											std::string target_file = root + "/.rms/" + game_name + "/" + c_rmsFilesList[selected_rms_file_idx];
											FILE* ft = fopen("/tmp/freej2me_rms_target", "w");
											if (ft) {
												fprintf(ft, "%s\n", target_file.c_str());
												fclose(ft);
											}
											sendCommandToJava(0x14, 0);
											apply_and_close_menu();
										}
									} else if (key == M_X) {
										if (!c_rmsFilesList.empty() && selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
											confirm_dialog_type = CONFIRM_DELETE_RMS_FILE;
											confirm_target_idx = selected_rms_file_idx;
											confirm_target_name = c_rmsFilesList[selected_rms_file_idx];
											confirm_selected_option = 1;
										}
									} else if (key == M_select || key == M_B) {
										c_menuLevel = MENU_LEVEL_RMS;
										anim_window_offset_y = 8.0f;
									}
								} else if (c_menuLevel == MENU_LEVEL_CHEAT) {
									if (c_cheatScanCount == 0) {
										if (key == M_LEFT) {
											c_cheatTargetValue -= 1;
										} else if (key == M_RIGHT) {
											c_cheatTargetValue += 1;
										} else if (key == M_L) {
											c_cheatTargetValue -= 100;
										} else if (key == M_R) {
											c_cheatTargetValue += 100;
										} else if (key == M_X) {
											c_cheatTargetValue -= 1000;
										} else if (key == M_Y) {
											c_cheatTargetValue += 1000;
										} else if (key == M_A) {
											execute_first_scan(c_cheatTargetValue);
										} else if (key == M_B) {
											c_menuLevel = MENU_LEVEL_MAIN;
											anim_window_offset_y = 8.0f;
										}
									} else if (c_cheatFilterEditing) {
										if (key == M_LEFT) {
											c_cheatTargetValue -= 1;
										} else if (key == M_RIGHT) {
											c_cheatTargetValue += 1;
										} else if (key == M_L) {
											c_cheatTargetValue -= 100;
										} else if (key == M_R) {
											c_cheatTargetValue += 100;
										} else if (key == M_X) {
											c_cheatTargetValue -= 1000;
										} else if (key == M_Y) {
											c_cheatTargetValue += 1000;
										} else if (key == M_A) {
											execute_next_scan(c_cheatTargetValue);
										} else if (key == M_select || key == M_B) {
											c_cheatFilterEditing = false;
										}
									} else if (c_cheatSelectedIndex < 0) {
										if (key == M_LEFT) {
											c_cheatSelectedIndex = -2;
										} else if (key == M_RIGHT) {
											c_cheatSelectedIndex = -1;
										} else if (key == M_DOWN) {
											if (!c_cheatCandidates.empty()) c_cheatSelectedIndex = 0;
										} else if (key == M_A) {
											if (c_cheatSelectedIndex == -2) {
												if (!c_cheatCandidates.empty()) c_cheatTargetValue = c_cheatCandidates[0].value;
												c_cheatFilterEditing = true;
											} else if (c_cheatSelectedIndex == -1) {
												reset_cheat_search();
											}
										} else if (key == M_B) {
											c_menuLevel = MENU_LEVEL_MAIN;
											anim_window_offset_y = 8.0f;
										}
									} else {
										if (key == M_UP) {
											if (c_cheatSelectedIndex == 0) c_cheatSelectedIndex = -2;
											else if (!c_cheatCandidates.empty()) c_cheatSelectedIndex = std::max(0, c_cheatSelectedIndex - 1);
										} else if (key == M_DOWN) {
											if (!c_cheatCandidates.empty()) c_cheatSelectedIndex = std::min((int)c_cheatCandidates.size() - 1, c_cheatSelectedIndex + 1);
										} else if (key == M_LEFT) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value -= 1;
											}
										} else if (key == M_RIGHT) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value += 1;
											}
										} else if (key == M_L) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value -= 100;
											}
										} else if (key == M_R) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value += 100;
											}
										} else if (key == M_X) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value -= 1000;
											}
										} else if (key == M_Y) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value += 1000;
											}
										} else if (key == M_A) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												apply_cheat_field(c_cheatSelectedIndex);
											}
										} else if (key == M_B) {
											c_menuLevel = MENU_LEVEL_MAIN;
											anim_window_offset_y = 8.0f;
										}
									}
								}
							}
						}
						break;
					}

					if (vk_active) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							if (key == M_X) {
								vk_mode = (vk_mode + 1) % 3;
								break;
							}
							if (key == KEY_0 || key == M_B) {
								sendKbAction(0);
								break;
							}
							int mapped_sdl_key = 0;
							if (key == M_UP) mapped_sdl_key = SDLK_UP;
							else if (key == M_DOWN) mapped_sdl_key = SDLK_DOWN;
							else if (key == M_LEFT) mapped_sdl_key = SDLK_LEFT;
							else if (key == M_RIGHT) mapped_sdl_key = SDLK_RIGHT;
							else if (key == KEY_OK || key == M_A) mapped_sdl_key = SDLK_RETURN;

							if (mapped_sdl_key != 0) {
								vk_handle_key(mapped_sdl_key);
								break;
							}
						} else if (event.type == SDL_JOYBUTTONUP) {
							if (key == M_UP || key == M_DOWN || key == M_LEFT || key == M_RIGHT 
								|| key == KEY_OK || key == M_A || key == M_X || key == KEY_0 || key == M_B) {
								break;
							}
						}
					}

					if (key == M_QUIT2 && M_QUIT2 >= 0) {
						capturing = false;
						sendKey(-1, true);
						fflush(stderr);
						break;
					}
					
					else if(key==KEY_RIGHT)
					{
						key=SDLK_w;
					}
					else if(key==KEY_0)
					{
						if(!ignore)
						{
							key=SDLK_0;
						}
						else
						{
							key=SDLK_x;
							ignore=0;
						}
						
						if(mod && event.type == SDL_JOYBUTTONDOWN)
						{
							key=SDLK_x;
							mod=0;
							rotate=(1+rotate)%3;
							ignore=1;
						}
					}
					else if(key==KEY_OK)
					{
						key=SDLK_RETURN;
						if(use_mouse)
						{
							sendKey(key, event.jbutton.state == SDL_PRESSED);
							fflush(stderr);
							break;
						}
					}
					else if(key==KEY_LEFT)
					{
						if(!ignore)
						{
							key=SDLK_q;
						}
						else
						{
							key=SDLK_x;
							ignore=0;
						}
						
						if(mod && event.type == SDL_JOYBUTTONDOWN)
						{
							key=SDLK_x;
							mod=0;
							use_mouse=1-use_mouse;
							ignore=1;
						}
					}
					else if(key==M_UP)
					{
						key=SDLK_UP;
						if(rotate==1) key=SDLK_RIGHT;
						else if(rotate==2) key=SDLK_LEFT;
						if(use_mouse && event.jbutton.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==M_DOWN)
					{
						key=SDLK_DOWN;
						if(rotate==1) key=SDLK_LEFT;
						else if(rotate==2) key=SDLK_RIGHT;
						if(use_mouse && event.jbutton.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==M_LEFT)
					{
						key=SDLK_LEFT;
						if(rotate==1) key=SDLK_UP;
						else if(rotate==2) key=SDLK_DOWN;
						if(use_mouse && event.jbutton.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==M_RIGHT)
					{
						key=SDLK_RIGHT;
						if(rotate==1) key=SDLK_DOWN;
						else if(rotate==2) key=SDLK_UP;
						if(use_mouse && event.jbutton.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==KEY_POUND)
					{
						if(!ignore) key=SDLK_r;
						else { key=SDLK_x; ignore=0; }
						
						if(mod && event.type == SDL_JOYBUTTONDOWN)
						{
							key=SDLK_c;
							mod=0;
							ignore=1;
						}
					}
					else if(key==KEY_STAR) key=SDLK_e;
					else if(key==KEY_1) key=SDLK_1;
					else if(key==KEY_7) key=SDLK_7;
					else if(key==KEY_3) key=SDLK_3;
					else if(key==KEY_9) key=SDLK_9;
					else if(key==M_VolP && M_VolP >= 0) key=SDLK_u;
					else if(key==M_VolS && M_VolS >= 0) key=SDLK_d;
					
					if (key == M_R3 && M_R3 >= 0)
					{
						bool pressed = (event.type == SDL_JOYBUTTONDOWN);
						touch_pressed = pressed;
						if (pressed) {
							crosshair_visible = true;
						}
						last_crosshair_activity_time = SDL_GetTicks();
						sendTouchEvent((int)cursor_x, (int)cursor_y, pressed);
						break;
					}

					if(event.type == SDL_JOYBUTTONDOWN && event.jbutton.button == M_select && M_select >= 0){mod=1;}
					else if(event.type == SDL_JOYBUTTONUP && event.jbutton.button == M_select && M_select >= 0){mod=0;}
					
					if(!use_mouse)
					{
						sendKey(key, event.jbutton.state == SDL_PRESSED);
					}
				}
				break;
				
				case SDL_JOYAXISMOTION:
				{
					if (vk_active) {
						break;
					}
					int cmdId = 0x20 + event.jaxis.axis;
					sendCommandToJava(cmdId, event.jaxis.value);

					#define AXIS_THRESHOLD 20000
					if (event.jaxis.axis == 0)
					{
						if (event.jaxis.value < -AXIS_THRESHOLD)
						{
							if (!state_ljoy_left) { state_ljoy_left = true; sendKey(VKEY_LJOY_LEFT, true); }
						}
						else if (event.jaxis.value > AXIS_THRESHOLD)
						{
							if (!state_ljoy_right) { state_ljoy_right = true; sendKey(VKEY_LJOY_RIGHT, true); }
						}
						else
						{
							if (state_ljoy_left) { state_ljoy_left = false; sendKey(VKEY_LJOY_LEFT, false); }
							if (state_ljoy_right) { state_ljoy_right = false; sendKey(VKEY_LJOY_RIGHT, false); }
						}
					}
					else if (event.jaxis.axis == 1)
					{
						if (event.jaxis.value < -AXIS_THRESHOLD)
						{
							if (!state_ljoy_up) { state_ljoy_up = true; sendKey(VKEY_LJOY_UP, true); }
						}
						else if (event.jaxis.value > AXIS_THRESHOLD)
						{
							if (!state_ljoy_down) { state_ljoy_down = true; sendKey(VKEY_LJOY_DOWN, true); }
						}
						else
						{
							if (state_ljoy_up) { state_ljoy_up = false; sendKey(VKEY_LJOY_UP, false); }
							if (state_ljoy_down) { state_ljoy_down = false; sendKey(VKEY_LJOY_DOWN, false); }
						}
					}
					else if (event.jaxis.axis == 2)
					{
						rjoy_axis_x = (float)event.jaxis.value;
						if (abs(event.jaxis.value) > 4000) {
							crosshair_visible = true;
							last_crosshair_activity_time = SDL_GetTicks();
						}
					}
					else if (event.jaxis.axis == 3)
					{
						rjoy_axis_y = (float)event.jaxis.value;
						if (abs(event.jaxis.value) > 4000) {
							crosshair_visible = true;
							last_crosshair_activity_time = SDL_GetTicks();
						}
					}
				}
				break;
				
				case SDL_KEYDOWN:
				case SDL_KEYUP:
				{
					int key = event.key.keysym.sym;

					if (key != SDLK_TAB && key != SDLK_RCTRL && event.type == SDL_KEYDOWN) {
						hotkey_pressed = false;
					}

					if (key == SDLK_TAB || key == SDLK_RCTRL) {
						if (event.type == SDL_KEYDOWN) {
							if (!event.key.repeat) {
								if (menu_active) {
									request_cancel_menu = true;
								} else {
									hotkey_pressed = true;
									hotkey_press_time = SDL_GetTicks();
									hotkey_triggered_menu = false;
								}
							}
						} else if (event.type == SDL_KEYUP) {
							if (hotkey_pressed) {
								hotkey_pressed = false;
								if (!hotkey_triggered_menu) {
									sendKey(key, true);
									sendKey(key, false);
									fflush(stderr);
								}
							}
						}
						break;
					}

					if (menu_active) {
						if (event.type == SDL_KEYDOWN) {
							if (confirm_dialog_type != CONFIRM_NONE) {
								if (key == SDLK_RETURN) {
									if (confirm_dialog_type == CONFIRM_CLOSE_GAME) {
										if (confirm_target_idx >= 0 && confirm_target_idx < (int)c_sessionNames.size()) {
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
											orig_sessionPresetRotations = c_sessionPresetRotations;
											orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
											orig_sessionSpeeds = c_sessionSpeeds;
											orig_sessionResolutions = c_sessionResolutions;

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
												request_scan_new_games = true;
											}
											write_freej2me_state();
										}
									} else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
										execute_delete_game();
									} else if (confirm_dialog_type == CONFIRM_EXIT_APP) {
										capturing = false;
										sendQuitEvent();
										exit(0);
									}
									confirm_dialog_type = CONFIRM_NONE;
								} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
									confirm_dialog_type = CONFIRM_NONE;
								}
							} else if (move_game_dialog_active) {
								if (key == SDLK_UP) {
									selected_folder_idx = std::max(0, selected_folder_idx - 1);
								} else if (key == SDLK_DOWN) {
									selected_folder_idx = std::min((int)move_dialog_items.size() - 1, selected_folder_idx + 1);
								} else if (key == SDLK_RETURN) {
									execute_move_game();
								} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
									move_game_dialog_active = false;
								}
							} else if (new_game_menu_active) {
								int num_cols = 6;
								if (key == SDLK_UP) {
									selected_new_game_idx = std::max(0, selected_new_game_idx - num_cols);
								} else if (key == SDLK_DOWN) {
									selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + num_cols);
								} else if (key == SDLK_LEFT) {
									selected_new_game_idx = std::max(0, selected_new_game_idx - 1);
								} else if (key == SDLK_RIGHT) {
									selected_new_game_idx = std::min((int)new_game_files.size() - 1, selected_new_game_idx + 1);
								} else if (key == SDLK_RETURN) {
									if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
										std::string target_name = new_game_names[selected_new_game_idx];
										last_selected_game_name = target_name;
										bool found_sess = false;
										for (size_t s = 0; s < c_sessionNames.size(); s++) {
											if (c_sessionNames[s] == target_name) {
												found_sess = true;
												c_sessionIndex = (int)s;
												c_switcherIndex = (int)s + 1;
												break;
											}
										}
										if (!found_sess) {
											c_sessionNames.push_back(target_name);
											c_sessionTextures.push_back(nullptr);
											c_sessionSpeeds.push_back(1.0f);
											c_sessionResolutions.push_back("240x320");
											std::vector<int> rots(NUM_RESOLUTION_PRESETS, 0);
											std::vector<int> sqs(NUM_RESOLUTION_PRESETS, 0);
											c_sessionPresetRotations.push_back(rots);
											c_sessionPresetScaleQualities.push_back(sqs);
											c_sessionCount = (int)c_sessionNames.size();
											c_sessionIndex = c_sessionCount - 1;
											c_switcherIndex = c_sessionCount;

											orig_sessionPresetRotations = c_sessionPresetRotations;
											orig_sessionPresetScaleQualities = c_sessionPresetScaleQualities;
											orig_sessionSpeeds = c_sessionSpeeds;
											orig_sessionResolutions = c_sessionResolutions;
											orig_sessionIndex = c_sessionIndex;

											std::string src_dir = c_rootPath;
											if (src_dir.empty()) src_dir = "/mnt/mmc/ROMS/J2ME";
											while (src_dir.length() > 1 && (src_dir.back() == '/' || src_dir.back() == '\\')) {
												src_dir.pop_back();
											}
											std::string full_path = src_dir + "/" + new_game_files[selected_new_game_idx];
											FILE* ft = fopen("/tmp/freej2me_target_jar", "w");
											if (ft) {
												fprintf(ft, "%s\n", full_path.c_str());
												fclose(ft);
											}

											sendCommandToJava(0x0C, selected_new_game_idx);
											pthread_mutex_lock(&g_ui_mutex);
											menu_active = false;
											new_game_menu_active = false;
											c_menuLevel = MENU_LEVEL_MAIN;
											free_session_icons();
											free_new_game_textures();
											pthread_mutex_unlock(&g_ui_mutex);
											hotkey_pressed = false;
											int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
											sendKey(select_key, false);
											sendCommandToJava(0x02, 0);
										} else {
											sendCommandToJava(0x08, c_sessionIndex);
											new_game_menu_active = false;
											request_apply_menu = true;
										}
									}
								} else if (key == SDLK_y || key == SDLK_LALT) {
									if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
										open_move_game_dialog(selected_new_game_idx);
									}
								} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
									request_back_to_main_menu = true;
								}
							} else {
								if (c_menuLevel == MENU_LEVEL_MAIN) {
									if (key == SDLK_UP) {
										c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 7) % 7;
									} else if (key == SDLK_DOWN) {
										c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 7;
									} else if (key == SDLK_LEFT) {
										handle_menu_change(false);
									} else if (key == SDLK_RIGHT) {
										handle_menu_change(true);
									} else if (key == SDLK_RETURN) {
										if (c_menuSelectedIndex == 0) {
											if (c_switcherIndex == 0) {
												request_scan_new_games = true;
											} else {
												request_apply_menu = true;
											}
										} else if (c_menuSelectedIndex == 2) {
											c_runInBackground = !c_runInBackground;
										} else if (c_menuSelectedIndex == 3) {
											c_menuLevel = MENU_LEVEL_SETTINGS;
											c_submenuSettingsIndex = 0;
											anim_settings_scroll = 0.0f;
											anim_window_offset_y = -8.0f;
										} else if (c_menuSelectedIndex == 4) {
											c_menuLevel = MENU_LEVEL_RMS;
											c_submenuRmsIndex = 0;
											anim_rms_y = 100.0f;
											anim_window_offset_y = -8.0f;
										} else if (c_menuSelectedIndex == 5) {
											load_cheat_fields();
											c_menuLevel = MENU_LEVEL_CHEAT;
											anim_window_offset_y = -8.0f;
										} else if (c_menuSelectedIndex == 6) {
											confirm_dialog_type = CONFIRM_EXIT_APP;
											confirm_selected_option = 1;
										}
									} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
										request_cancel_menu = true;
									}
								} else if (c_menuLevel == MENU_LEVEL_SETTINGS) {
									if (key == SDLK_UP) {
										c_submenuSettingsIndex = (c_submenuSettingsIndex - 1 + 8) % 8;
									} else if (key == SDLK_DOWN) {
										c_submenuSettingsIndex = (c_submenuSettingsIndex + 1) % 8;
									} else if (key == SDLK_LEFT) {
										handle_menu_change(false);
									} else if (key == SDLK_RIGHT) {
										handle_menu_change(true);
									} else if (key == SDLK_RETURN) {
										if (c_submenuSettingsIndex == 2) {
											c_scaleQuality = 1 - c_scaleQuality;
										} else if (c_submenuSettingsIndex == 4 || c_submenuSettingsIndex == 5) {
											handle_menu_change(true);
										} else if (c_submenuSettingsIndex == 6) {
											request_apply_menu = true;
											sendCommandToJava(0x0A, 0);
										} else if (c_submenuSettingsIndex == 7) {
											c_showKey = !c_showKey;
										} else {
											handle_menu_change(true);
										}
									} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
										c_menuLevel = MENU_LEVEL_MAIN;
										anim_window_offset_y = 8.0f;
									}
								} else if (c_menuLevel == MENU_LEVEL_RMS) {
									if (key == SDLK_UP) {
										c_submenuRmsIndex = (c_submenuRmsIndex - 1 + 3) % 3;
									} else if (key == SDLK_DOWN) {
										c_submenuRmsIndex = (c_submenuRmsIndex + 1) % 3;
									} else if (key == SDLK_LEFT) {
										handle_menu_change(false);
									} else if (key == SDLK_RIGHT) {
										handle_menu_change(true);
									} else if (key == SDLK_RETURN) {
										if (c_submenuRmsIndex == 0) {
											sendCommandToJava(0x13, 0);
											apply_and_close_menu();
										} else if (c_submenuRmsIndex == 1) {
											scan_rms_backup_files();
											c_menuLevel = MENU_LEVEL_RMS_LIST;
											selected_rms_file_idx = 0;
											anim_rms_list_scroll = 0.0f;
											anim_window_offset_y = -8.0f;
										} else if (c_submenuRmsIndex == 2) {
											confirm_dialog_type = CONFIRM_CLEAR_RMS;
											confirm_selected_option = 1;
										}
									} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
										c_menuLevel = MENU_LEVEL_MAIN;
										anim_window_offset_y = 8.0f;
									}
								} else if (c_menuLevel == MENU_LEVEL_RMS_LIST) {
									if (key == SDLK_UP) {
										selected_rms_file_idx = std::max(0, selected_rms_file_idx - 1);
									} else if (key == SDLK_DOWN) {
										selected_rms_file_idx = std::min((int)c_rmsFilesList.size() - 1, selected_rms_file_idx + 1);
									} else if (key == SDLK_RETURN) {
										if (!c_rmsFilesList.empty() && selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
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
											std::string target_file = root + "/.rms/" + game_name + "/" + c_rmsFilesList[selected_rms_file_idx];
											FILE* ft = fopen("/tmp/freej2me_rms_target", "w");
											if (ft) {
												fprintf(ft, "%s\n", target_file.c_str());
												fclose(ft);
											}
											sendCommandToJava(0x14, 0);
											apply_and_close_menu();
										}
									} else if (key == SDLK_x || key == SDLK_DELETE) {
										if (!c_rmsFilesList.empty() && selected_rms_file_idx >= 0 && selected_rms_file_idx < (int)c_rmsFilesList.size()) {
											confirm_dialog_type = CONFIRM_DELETE_RMS_FILE;
											confirm_target_idx = selected_rms_file_idx;
											confirm_target_name = c_rmsFilesList[selected_rms_file_idx];
											confirm_selected_option = 1;
										}
									} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
										c_menuLevel = MENU_LEVEL_RMS;
										anim_window_offset_y = 8.0f;
									}
								} else if (c_menuLevel == MENU_LEVEL_CHEAT) {
									if (c_cheatScanCount == 0) {
										if (key == SDLK_LEFT) { c_cheatTargetValue -= 1; }
										else if (key == SDLK_RIGHT) { c_cheatTargetValue += 1; }
										else if (key == SDLK_PAGEUP) { c_cheatTargetValue -= 100; }
										else if (key == SDLK_PAGEDOWN) { c_cheatTargetValue += 100; }
										else if (key == SDLK_RETURN || key == SDLK_SPACE) {
											execute_first_scan(c_cheatTargetValue);
										}
										else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
											c_menuLevel = MENU_LEVEL_MAIN;
											anim_window_offset_y = 8.0f;
										}
									} else if (c_cheatFilterEditing) {
										if (key == SDLK_LEFT) { c_cheatTargetValue -= 1; }
										else if (key == SDLK_RIGHT) { c_cheatTargetValue += 1; }
										else if (key == SDLK_PAGEUP) { c_cheatTargetValue -= 100; }
										else if (key == SDLK_PAGEDOWN) { c_cheatTargetValue += 100; }
										else if (key == SDLK_RETURN || key == SDLK_SPACE) {
											execute_next_scan(c_cheatTargetValue);
										}
										else if (key == SDLK_TAB || key == SDLK_ESCAPE || key == SDLK_RCTRL) {
											c_cheatFilterEditing = false;
										}
									} else if (c_cheatSelectedIndex < 0) {
										if (key == SDLK_LEFT) { c_cheatSelectedIndex = -2; }
										else if (key == SDLK_RIGHT) { c_cheatSelectedIndex = -1; }
										else if (key == SDLK_DOWN && !c_cheatCandidates.empty()) { c_cheatSelectedIndex = 0; }
										else if (key == SDLK_RETURN || key == SDLK_SPACE) {
											if (c_cheatSelectedIndex == -2) {
												if (!c_cheatCandidates.empty()) c_cheatTargetValue = c_cheatCandidates[0].value;
												c_cheatFilterEditing = true;
											} else if (c_cheatSelectedIndex == -1) {
												reset_cheat_search();
											}
										} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
											c_menuLevel = MENU_LEVEL_MAIN;
											anim_window_offset_y = 8.0f;
										}
									} else {
										if (key == SDLK_UP) {
											if (c_cheatSelectedIndex == 0) c_cheatSelectedIndex = -2;
											else if (!c_cheatCandidates.empty()) c_cheatSelectedIndex = std::max(0, c_cheatSelectedIndex - 1);
										} else if (key == SDLK_DOWN) {
											if (!c_cheatCandidates.empty()) c_cheatSelectedIndex = std::min((int)c_cheatCandidates.size() - 1, c_cheatSelectedIndex + 1);
										} else if (key == SDLK_LEFT) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value -= 1;
											}
										} else if (key == SDLK_RIGHT) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value += 1;
											}
										} else if (key == SDLK_PAGEUP) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value -= 100;
											}
										} else if (key == SDLK_PAGEDOWN) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												c_cheatCandidates[c_cheatSelectedIndex].value += 100;
											}
										} else if (key == SDLK_RETURN || key == SDLK_SPACE) {
											if (!c_cheatCandidates.empty() && c_cheatSelectedIndex >= 0 && c_cheatSelectedIndex < (int)c_cheatCandidates.size()) {
												apply_cheat_field(c_cheatSelectedIndex);
											}
										} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
											c_menuLevel = MENU_LEVEL_MAIN;
											anim_window_offset_y = 8.0f;
										}
									}
								}
							}
						}
						break;
					}

					if(key==SDLK_UP)
					{
						if(rotate==1) key=SDLK_RIGHT;
						else if(rotate==2) key=SDLK_LEFT;
						if(use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==SDLK_DOWN)
					{
						if(rotate==1) key=SDLK_LEFT;
						else if(rotate==2) key=SDLK_RIGHT;
						if(use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==SDLK_LEFT)
					{
						if(rotate==1) key=SDLK_UP;
						else if(rotate==2) key=SDLK_DOWN;
						if(use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					}
					else if(key==SDLK_RIGHT)
					{
						if(rotate==1) key=SDLK_DOWN;
						else if(rotate==2) key=SDLK_UP;
						if(use_mouse && event.key.state == SDL_PRESSED) updateMouse(key);
					}
					
					if(!use_mouse)
					{
						sendKey(key, event.key.state == SDL_PRESSED);
					}
				}
				break;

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
		
		if(!capturing)
		{
			break;
		}
		
		tick();
	}
	fflush(stderr);
	pthread_exit(NULL);
}

int keyname2keycode(const char * name)
{
	if(strcmp(name,"X")==0) return M_X;
	else if(strcmp(name,"B")==0) return M_B;
	else if(strcmp(name,"A")==0) return M_A;
	else if(strcmp(name,"SELECT")==0) return M_select;
	else if(strcmp(name,"START")==0) return M_start;
	else if(strcmp(name,"Y")==0) return M_Y;
	else if(strcmp(name,"L")==0) return M_L;
	else if(strcmp(name,"R")==0) return M_R;
	else if(strcmp(name,"L2")==0) return M_L2;
	else if(strcmp(name,"R2")==0) return M_R2;
	return 0;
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

int loadConfig() {
    FILE *file = fopen("keymap.cfg", "r");
    if (file == NULL) {
		defaultKeymap();
        return -1;
    }
 
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
 
	char *data = (char*)malloc(length + 1);
	size_t read_count = fread(data, 1, length, file);
	fclose(file);
	if (read_count != (size_t)length) {
		defaultKeymap();
		free(data);
		return -1;
	}
	data[length] = '\0';
    cJSON *json = cJSON_Parse(data);
    if (json == NULL) {
        cJSON_Delete(json);
        free(data);
		defaultKeymap();
        return -1;
    }
	
	try{
		cJSON *name = cJSON_GetObjectItem(json, "左键");
		if (name && name->valuestring) KEY_LEFT=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "右键");
		if (name && name->valuestring) KEY_RIGHT=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "OK");
		if (name && name->valuestring) KEY_OK=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "*");
		if (name && name->valuestring) KEY_STAR=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "#");
		if (name && name->valuestring) KEY_POUND=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "0");
		if (name && name->valuestring) KEY_0=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "1");
		if (name && name->valuestring) KEY_1=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "3");
		if (name && name->valuestring) KEY_3=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "7");
		if (name && name->valuestring) KEY_7=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "9");
		if (name && name->valuestring) KEY_9=keyname2keycode(name->valuestring);
	}
	catch(std::exception& e)
	{
		defaultKeymap();
		cJSON_Delete(json);
		free(data);
		return -1;
	}
 
    cJSON_Delete(json);
    free(data);
    return 0;
}

#include <sys/wait.h>
#include <sys/types.h>

static pid_t g_child_java_pid = -1;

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

	int scale_quality = 0;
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

	// Always start with a clean single-session for the launched game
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
	c_sessionResolutions.push_back("320x240");
	c_sessionPresetRotations.clear();
	c_sessionPresetRotations.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 0));
	c_sessionPresetScaleQualities.clear();
	c_sessionPresetScaleQualities.push_back(std::vector<int>(NUM_RESOLUTION_PRESETS, 0));

	write_freej2me_state();

	// STEP 1: IMMEDIATELY initialize SDL Window and display Loading Screen on screen (<10ms)!
	init(scale_quality);
	initButtonStates();

	// STEP 2: Setup bidirectional pipes and fork/exec Java in background
	int pipe_video[2]; // Java stdout -> SDL stdin
	int pipe_keys[2];  // SDL stderr -> Java stdin
	if (pipe(pipe_video) == 0 && pipe(pipe_keys) == 0) {
		pid_t pid = fork();
		if (pid == 0) {
			// Child: Java Process
			close(pipe_video[0]);
			close(pipe_keys[1]);
			dup2(pipe_video[1], STDOUT_FILENO);
			close(pipe_video[1]);
			dup2(pipe_keys[0], STDIN_FILENO);
			close(pipe_keys[0]);
			setenv("FREEJ2ME_EMBEDDED", "1", 1);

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
			       "-XX:TieredStopAtLevel=1",
			       "-Xverify:none",
			       min_heap_arg,
			       max_heap_arg,
			       "-jar", jar_bin,
			       jar_path, width_str, height_str, sound_str,
			       (char*)NULL);
			_exit(1);
		} else if (pid > 0) {
			// Parent: SDL Interface
			close(pipe_video[1]);
			close(pipe_keys[0]);
			dup2(pipe_video[0], STDIN_FILENO);
			close(pipe_video[0]);
			dup2(pipe_keys[1], STDERR_FILENO);
			close(pipe_keys[1]);
			g_child_java_pid = pid;
		}
	}
	
	loadConfig();
	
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
	SDL_ShowCursor(false);
	SDL_Quit();
	return 0;
}
