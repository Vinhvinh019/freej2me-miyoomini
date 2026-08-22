/*
Anbu, an interface between FreeJ2ME emulator and SDL2
Shared Core Engine (sdl2_core)
*/

#include "sdl2_core.h"
#include <iostream>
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
/// End crash log
static DeviceConfig g_config;
/// Crash log

// Forward declaration of session variables used in logging
extern int c_sessionIndex;
extern std::vector<std::string> c_sessionNames;

// Crash Logger for SDL2 Core
static void log_sdl_crash(const char* title, const char* details)
{
	FILE* f = fopen("crash.log", "a");
	if (f)
	{
		time_t now = time(NULL);
		char time_str[64];
		struct tm tm_info;
		localtime_r(&now, &tm_info);
		strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &tm_info);

		fprintf(f, "================================================================================\n");
		fprintf(f, "[CRASH / FATAL ERROR] %s\n", time_str);
		fprintf(f, "Component: SDL2 CORE (C++)\n");
		fprintf(f, "Source: %s\n", title ? title : "SDL Core");
		if (details && details[0] != '\0') {
			fprintf(f, "Message: %s\n", details);
		}
		if (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionNames.size()) {
			fprintf(f, "Active Game: %s\n", c_sessionNames[c_sessionIndex].c_str());
			fprintf(f, "Session: %d / %d\n", c_sessionIndex + 1, (int)c_sessionNames.size());
		}
		fprintf(f, "================================================================================\n\n");
		fflush(f);
		fclose(f);
	}
	std::cerr << "[SDL2 FATAL] " << (title ? title : "") << ": " << (details ? details : "") << std::endl;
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

	FILE* f = fopen("crash.log", "a");
	if (f)
	{
		time_t now = time(NULL);
		char time_str[64];
		struct tm tm_info;
		localtime_r(&now, &tm_info);
		strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &tm_info);

		fprintf(f, "================================================================================\n");
		fprintf(f, "[CRASH / FATAL SIGNAL] %s\n", time_str);
		fprintf(f, "Component: SDL2 CORE (C++)\n");
		fprintf(f, "Signal: %s (Code: %d)\n", sig_name, sig);
		if (info && info->si_addr) {
			fprintf(f, "Fault Address: %p\n", info->si_addr);
		}
		if (c_sessionIndex >= 0 && c_sessionIndex < (int)c_sessionNames.size()) {
			fprintf(f, "Active Game: %s\n", c_sessionNames[c_sessionIndex].c_str());
			fprintf(f, "Session: %d / %d\n", c_sessionIndex + 1, (int)c_sessionNames.size());
		}
#if defined(__linux__) && !defined(__ANDROID__)
		void *callstack[32];
		int frames = backtrace(callstack, 32);
		fprintf(f, "Callstack Backtrace (%d frames):\n", frames);
		backtrace_symbols_fd(callstack, frames, fileno(f));
#endif
		fprintf(f, "================================================================================\n\n");
		fflush(f);
		fclose(f);
	}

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

uint32_t frameDeadline = 0;
uint32_t m_timer=0;
uint32_t j_btn=0;

// Virtual Keyboard
static bool vk_active = false;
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
    fscanf(f, "%d", &val);
    fclose(f);
    bool new_active = (val == 1);
    if (new_active && !vk_active) {
        vk_row = 0; vk_col = 0; vk_mode = VK_MODE_LOWER;
    }
    vk_active = new_active;
}

static void sendKbChar(char c) {
    unsigned char bytes[5];
    bytes[0] = 0x30;
    bytes[1] = (unsigned char)c;
    bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    fwrite(&bytes, sizeof(char), 5, stderr);
    fflush(stderr);
}

static void sendKbAction(int action) {
    unsigned char bytes[5];
    bytes[0] = 0x40;
    bytes[1] = (unsigned char)action;
    bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    fwrite(&bytes, sizeof(char), 5, stderr);
    fflush(stderr);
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

void LimitFrameRate()
{
    const int refreshDelay = 16666;
    uint32_t tc = SDL_GetTicks() * 1000;
    uint32_t v = 0;
    if (frameDeadline > tc)
    {
        v = tc % refreshDelay;
        SDL_Delay(v / 1000 + 1);
    }
    frameDeadline = tc + v + refreshDelay;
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

	fwrite(bytes, sizeof(unsigned char), 5, stderr);
	fflush(stderr);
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
	
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
}

void sendCommandToJava(unsigned char cmd_id, int value)
{
	unsigned char bytes [5];
	bytes[0] = 0x20;
	bytes[1] = cmd_id;
	bytes[2] = (unsigned char) (value >> 16 & 0xFF);
	bytes[3] = (unsigned char) (value >> 8 & 0xFF);
	bytes[4] = (unsigned char) (value & 0xFF);
	
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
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
			size_t chunk = fread(buffer + bytes_read, sizeof(char), count - bytes_read, stdin);
			if (chunk == 0) {
				return -1;
			}
			bytes_read += chunk;
		} else if (ret == 0) {
			if (bytes_read == 0) {
				return 0;
			}
		} else {
			return -1;
		}
	}
	return 1;
}

int updateFrameTimeout(size_t num_chars, unsigned char* buffer, int timeout_ms)
{
	return readExactTimeout(buffer, num_chars, timeout_ms);
}

// Menu State and UI Drawing
bool menu_active = false;
static Uint32 last_menu_input_time = 0;
int c_menuSelectedIndex = 0;
int c_rotation = 0;
float c_speedMultiplier = 1.2f;
int c_scaleQuality = 0;
bool c_showKey = false;
int c_showFpsPosition = 0;
bool c_runInBackground = false;
int c_sessionIndex = 0;
int c_sessionCount = 1;
std::vector<std::string> c_sessionNames;
std::vector<float> c_sessionSpeeds;
std::vector<std::string> c_sessionResolutions;
std::vector<std::vector<int>> c_sessionPresetRotations;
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

std::string c_rootPath = "";

void read_freej2me_state() {
    FILE* fp = fopen("freej2me_state.txt", "r");
    if (fp) {
        char line1[32];
        char line2[32];
        char line3[1024];
        char line4[1024];
        char line5[1024];
        char line6[1024];
        if (fgets(line1, sizeof(line1), fp)) {
            c_sessionIndex = atoi(line1);
            if (c_sessionIndex < 0) c_sessionIndex = 0;
        }
        if (fgets(line2, sizeof(line2), fp)) {
            c_sessionCount = atoi(line2);
            if (c_sessionCount < 1) c_sessionCount = 1;
        }
        if (fgets(line3, sizeof(line3), fp)) {
            size_t len = strlen(line3);
            while (len > 0 && (line3[len-1] == '\n' || line3[len-1] == '\r')) {
                line3[len-1] = '\0';
                len--;
            }
            c_sessionNames.clear();
            std::string names_str = line3;
            std::stringstream ss(names_str);
            std::string name;
            while (std::getline(ss, name, '|')) {
                c_sessionNames.push_back(name);
            }
        }
        if (fgets(line4, sizeof(line4), fp)) {
            size_t len = strlen(line4);
            while (len > 0 && (line4[len-1] == '\n' || line4[len-1] == '\r')) {
                line4[len-1] = '\0';
                len--;
            }
            if (len > 0) {
                c_rootPath = line4;
            }
        }
        if (fgets(line5, sizeof(line5), fp)) {
            size_t len = strlen(line5);
            while (len > 0 && (line5[len-1] == '\n' || line5[len-1] == '\r')) {
                line5[len-1] = '\0';
                len--;
            }
            c_sessionSpeeds.clear();
            std::string speeds_str = line5;
            std::stringstream ss(speeds_str);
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
        if (fgets(line6, sizeof(line6), fp)) {
            size_t len = strlen(line6);
            while (len > 0 && (line6[len-1] == '\n' || line6[len-1] == '\r')) {
                line6[len-1] = '\0';
                len--;
            }
            c_sessionResolutions.clear();
            std::string res_str = line6;
            std::stringstream ss(res_str);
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
        char line7[1024];
        if (fgets(line7, sizeof(line7), fp)) {
            size_t len = strlen(line7);
            while (len > 0 && (line7[len-1] == '\n' || line7[len-1] == '\r')) {
                line7[len-1] = '\0';
                len--;
            }
            c_sessionPresetRotations.clear();
            std::string all_rot_str = line7;
            std::stringstream ss(all_rot_str);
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
                if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                    c_rotation = c_sessionPresetRotations[targetIdx][c_resolutionIndex];
                }
            }
        }
        fclose(fp);
    }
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
        fclose(fp);
    }
}

void free_new_game_textures() {
    for (auto tex : new_game_textures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    new_game_textures.clear();
    new_game_icon_requested.clear();
    new_game_icon_check_time.clear();
    new_game_icon_request_time.clear();
}

void scan_new_games(SDL_Renderer* renderer) {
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
}

void load_session_icons(SDL_Renderer* renderer) {
    for (auto tex : c_sessionTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    c_sessionTextures.clear();
    
    for (int i = 0; i < (int)c_sessionNames.size(); i++) {
        std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + c_sessionNames[i] + ".bmp";
        SDL_Surface* bmp = SDL_LoadBMP(bmp_path.c_str());
        if (bmp) {
            SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
            SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, bmp);
            SDL_FreeSurface(bmp);
            c_sessionTextures.push_back(tex);
        } else {
            c_sessionTextures.push_back(nullptr);
        }
    }
}

void free_session_icons() {
    for (auto tex : c_sessionTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    c_sessionTextures.clear();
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
int orig_sessionIndex = 0;
std::vector<std::vector<int>> orig_sessionPresetRotations;
std::vector<float> orig_sessionSpeeds;
std::vector<std::string> orig_sessionResolutions;

void open_menu() {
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
    orig_sessionIndex = c_sessionIndex;
    orig_sessionPresetRotations = c_sessionPresetRotations;
    orig_sessionSpeeds = c_sessionSpeeds;
    orig_sessionResolutions = c_sessionResolutions;

    c_switcherIndex = c_sessionIndex + 1;
    c_menuSelectedIndex = 0;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    menu_active = true;
    sendCommandToJava(0x01, 0);
}

void apply_and_close_menu() {
    hotkey_pressed = false;
    int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
    sendKey(select_key, false);

    menu_active = false;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    free_session_icons();
    free_new_game_textures();
    
    if (c_switcherIndex > 0) {
        c_sessionIndex = c_switcherIndex - 1;
    }
    int targetSess = c_sessionIndex;

    // Revert unselected resolutions/sessions to original saved values
    c_sessionPresetRotations = orig_sessionPresetRotations;
    c_sessionSpeeds = orig_sessionSpeeds;
    c_sessionResolutions = orig_sessionResolutions;

    // Commit only the active resolution and active settings
    if (targetSess >= 0 && targetSess < (int)c_sessionPresetRotations.size()) {
        if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
            c_sessionPresetRotations[targetSess][c_resolutionIndex] = c_rotation;
        }
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionResolutions.size()) {
        c_sessionResolutions[targetSess] = RESOLUTION_PRESETS[c_resolutionIndex].label;
    }
    if (targetSess >= 0 && targetSess < (int)c_sessionSpeeds.size()) {
        c_sessionSpeeds[targetSess] = c_speedMultiplier;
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
        sendCommandToJava(0x04, (int)(c_speedMultiplier * 10));
    }
    if (c_scaleQuality != orig_scaleQuality) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
        sendCommandToJava(0x09, c_scaleQuality);
    }
    if (c_showKey != orig_showKey) {
        sendCommandToJava(0x05, c_showKey ? 1 : 0);
    }
    if (c_showFpsPosition != orig_showFpsPosition) {
        sendCommandToJava(0x06, c_showFpsPosition);
    }
    if (c_runInBackground != orig_runInBackground) {
        sendCommandToJava(0x07, c_runInBackground ? 1 : 0);
    }

    write_freej2me_state();
    sendCommandToJava(0x02, 0);
}

void cancel_and_close_menu() {
    hotkey_pressed = false;
    int select_key = (KEY_STAR != 0) ? KEY_STAR : SDLK_e;
    sendKey(select_key, false);

    menu_active = false;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    free_session_icons();
    free_new_game_textures();
    
    c_sessionPresetRotations = orig_sessionPresetRotations;
    c_sessionSpeeds = orig_sessionSpeeds;
    c_sessionResolutions = orig_sessionResolutions;
    c_rotation = orig_rotation;
    c_speedMultiplier = orig_speedMultiplier;
    c_resolutionIndex = orig_resolutionIndex;
    c_scaleQuality = orig_scaleQuality;
    c_showKey = orig_showKey;
    c_showFpsPosition = orig_showFpsPosition;
    c_runInBackground = orig_runInBackground;
    c_sessionIndex = orig_sessionIndex;

    rotate = orig_rotation;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
    
    sendCommandToJava(0x02, 0);
}

const float SPEED_STEPS[] = {
    0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.2f, 1.5f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f, 15.0f, 20.0f
};
const int NUM_SPEED_STEPS = sizeof(SPEED_STEPS) / sizeof(SPEED_STEPS[0]);

float float_abs(float x) {
    return x < 0 ? -x : x;
}

int get_closest_speed_step_index(float speed) {
    int closest_idx = 0;
    float min_diff = 999.0f;
    for (int i = 0; i < NUM_SPEED_STEPS; i++) {
        float diff = float_abs(SPEED_STEPS[i] - speed);
        if (diff < min_diff) {
            min_diff = diff;
            closest_idx = i;
        }
    }
    return closest_idx;
}

void handle_menu_change(bool right) {
    int dir = right ? 1 : -1;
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
        case 2: { // Độ phân giải
            c_resolutionIndex = (c_resolutionIndex + dir + NUM_RESOLUTION_PRESETS) % NUM_RESOLUTION_PRESETS;
            int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
            if (currentTarget >= 0 && currentTarget < (int)c_sessionResolutions.size()) {
                c_sessionResolutions[currentTarget] = RESOLUTION_PRESETS[c_resolutionIndex].label;
            }
            if (currentTarget >= 0 && currentTarget < (int)c_sessionPresetRotations.size()) {
                if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                    c_rotation = c_sessionPresetRotations[currentTarget][c_resolutionIndex];
                }
            }
            break;
        }
        case 3: { // Xoay màn hình (ngay dưới Độ phân giải)
            c_rotation = (c_rotation + dir + 4) % 4;
            int currentTarget = (c_switcherIndex > 0) ? (c_switcherIndex - 1) : c_sessionIndex;
            if (currentTarget >= 0 && currentTarget < (int)c_sessionPresetRotations.size()) {
                if (c_resolutionIndex >= 0 && c_resolutionIndex < NUM_RESOLUTION_PRESETS) {
                    c_sessionPresetRotations[currentTarget][c_resolutionIndex] = c_rotation;
                }
            }
            break;
        }
        case 4:
            c_scaleQuality = 1 - c_scaleQuality;
            break;
        case 5:
            c_showKey = !c_showKey;
            break;
        case 6:
            c_showFpsPosition = (c_showFpsPosition + dir + 5) % 5;
            break;
        case 7:
            c_runInBackground = !c_runInBackground;
            break;
    }
}

enum ConfirmType {
    CONFIRM_NONE = 0,
    CONFIRM_CLOSE_GAME,
    CONFIRM_DELETE_GAME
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
    if (target_idx < 0 || target_idx >= (int)new_game_files.size()) return;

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
}

void execute_move_game() {
    if (move_target_game_idx < 0 || move_target_game_idx >= (int)new_game_files.size()) {
        move_game_dialog_active = false;
        return;
    }
    if (selected_folder_idx < 0 || selected_folder_idx >= (int)move_dialog_items.size()) {
        move_game_dialog_active = false;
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
        } else {
            printf("[execute_move_game] Renamed %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);

            std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + game_name + ".bmp";
            remove(bmp_path.c_str());
            std::string png_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + game_name + ".png";
            remove(png_path.c_str());

            std::string new_game_name = new_file.substr(0, new_file.length() - 4);
            new_game_files[move_target_game_idx] = new_file;
            new_game_names[move_target_game_idx] = new_game_name;

            if (move_target_game_idx < (int)new_game_textures.size() && new_game_textures[move_target_game_idx]) {
                SDL_DestroyTexture(new_game_textures[move_target_game_idx]);
                new_game_textures[move_target_game_idx] = nullptr;
            }
            if (move_target_game_idx < (int)new_game_icon_requested.size()) {
                new_game_icon_requested[move_target_game_idx] = false;
            }
        }
    } else { // MOVE_ITEM_FOLDER
        std::string target_dir = item.target_path;
        std::string src_jar = src_dir + "/" + filename;
        std::string dst_jar = target_dir + "/" + filename;

        if (!move_file(src_jar, dst_jar)) {
            printf("[execute_move_game] Failed to move %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);
        } else {
            printf("[execute_move_game] Moved %s to %s\n", src_jar.c_str(), dst_jar.c_str());
            fflush(stdout);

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
}

void draw_move_game_dialog(SDL_Renderer* renderer) {
    if (!move_game_dialog_active) return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 195);
    SDL_RenderFillRect(renderer, NULL);

    SDL_Rect box = { 70, 80, 500, 320 };
    SDL_SetRenderDrawColor(renderer, 25, 32, 48, 250);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
    SDL_RenderDrawRect(renderer, &box);
    SDL_Rect inner_box = { 72, 82, 496, 316 };
    SDL_SetRenderDrawColor(renderer, 50, 70, 100, 255);
    SDL_RenderDrawRect(renderer, &inner_box);

    SDL_Color gold = { 255, 215, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 0, 220, 255, 255 };
    SDL_Color gray = { 160, 160, 160, 255 };
    SDL_Color green = { 100, 255, 130, 255 };

    draw_string(renderer, "CHUYỂN THƯ MỤC / ĐỔI TÊN", 90, 95, 1, gold);

    std::string name_disp = "Tệp hiện tại: " + move_target_game_name + ".jar";
    if (name_disp.length() > 100) name_disp = name_disp.substr(0, 97) + "...";
    draw_string(renderer, name_disp, 90, 115, 1, cyan);

    SDL_SetRenderDrawColor(renderer, 60, 80, 110, 255);
    SDL_RenderDrawLine(renderer, 90, 133, 550, 133);

    SDL_Rect list_area = { 90, 140, 460, 210 };
    SDL_SetRenderDrawColor(renderer, 18, 24, 36, 255);
    SDL_RenderFillRect(renderer, &list_area);
    SDL_SetRenderDrawColor(renderer, 45, 60, 85, 255);
    SDL_RenderDrawRect(renderer, &list_area);

    if (move_dialog_items.empty()) {
        draw_string_centered(renderer, "Không tìm thấy tùy chọn hoặc thư mục!", 320, 230, 1, gray);
    } else {
        int item_height = 36;
        int max_items = 5;
        int scroll_offset = 0;
        if (selected_folder_idx >= max_items) {
            scroll_offset = selected_folder_idx - max_items + 1;
        }

        SDL_RenderSetClipRect(renderer, &list_area);

        for (int i = scroll_offset; i < std::min((int)move_dialog_items.size(), scroll_offset + max_items); i++) {
            int item_y = 145 + (i - scroll_offset) * item_height;
            SDL_Rect item_rect = { 95, item_y, 450, item_height - 4 };

            bool is_sel = (i == selected_folder_idx);
            bool is_rename = (move_dialog_items[i].type == MOVE_ITEM_RENAME);

            if (is_sel) {
                if (is_rename) {
                    SDL_SetRenderDrawColor(renderer, 25, 95, 75, 255);
                } else {
                    SDL_SetRenderDrawColor(renderer, 35, 100, 160, 255);
                }
                SDL_RenderFillRect(renderer, &item_rect);
                SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
                SDL_RenderDrawRect(renderer, &item_rect);
                SDL_Rect inner_sel = { 96, item_y + 1, 448, item_height - 6 };
                SDL_RenderDrawRect(renderer, &inner_sel);
            } else {
                if (is_rename) {
                    SDL_SetRenderDrawColor(renderer, 20, 42, 38, 255);
                } else {
                    SDL_SetRenderDrawColor(renderer, 28, 36, 52, 255);
                }
                SDL_RenderFillRect(renderer, &item_rect);
                SDL_SetRenderDrawColor(renderer, 50, 65, 90, 255);
                SDL_RenderDrawRect(renderer, &item_rect);
            }

            std::string disp_text = move_dialog_items[i].display_label;
            if (disp_text.length() > 40) disp_text = disp_text.substr(0, 37) + "...";

            SDL_Color text_color = white;
            if (is_sel) {
                text_color = gold;
            } else if (is_rename) {
                text_color = green;
            }

            draw_string(renderer, disp_text, 110, item_y + 8, 1, text_color);
        }

        SDL_RenderSetClipRect(renderer, NULL);
    }

    draw_string(renderer, "Lên/Xuống: Chọn | A: Thực hiện | B/Select: Hủy", 90, 365, 1, gray);
}

void draw_confirm_dialog(SDL_Renderer* renderer) {
    if (confirm_dialog_type == CONFIRM_NONE) return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 190);
    SDL_RenderFillRect(renderer, NULL);

    SDL_Rect box = { 80, 155, 480, 170 };
    SDL_SetRenderDrawColor(renderer, 25, 32, 48, 250);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
    SDL_RenderDrawRect(renderer, &box);
    SDL_Rect inner_box = { 82, 157, 476, 166 };
    SDL_SetRenderDrawColor(renderer, 50, 70, 100, 255);
    SDL_RenderDrawRect(renderer, &inner_box);

    SDL_Color gold = { 255, 215, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 0, 220, 255, 255 };
    SDL_Color red = { 255, 80, 80, 255 };

    std::string title = "";
    if (confirm_dialog_type == CONFIRM_CLOSE_GAME) {
        title = "ĐÓNG GAME ĐANG CHẠY?";
        draw_string(renderer, title, 100, 170, 1, gold);
    } else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
        title = "XÓA GAME KHỎI MENU?";
        draw_string(renderer, title, 100, 170, 1, red);
    }

    std::string name_disp = confirm_target_name;
    if (name_disp.length() <= 100) {
        draw_string(renderer, name_disp, 100, 202, 1, cyan);
    } else {
        std::string line1 = name_disp.substr(0, 50);
        std::string line2 = name_disp.length() > 50 ? (name_disp.substr(50, 50) + "...") : name_disp.substr(50);
        draw_string(renderer, line1, 100, 198, 1, cyan);
        draw_string(renderer, line2, 100, 216, 1, cyan);
    }

    draw_string(renderer, "Lên/Xuống: Chọn  A: Chọn  B: Hủy", 100, 295, 1, SDL_Color{160, 160, 160, 255});

    SDL_Rect btn_ok = { 425, 172, 120, 36 };
    SDL_Rect btn_cancel = { 425, 222, 120, 36 };

    if (confirm_selected_option == 1) {
        if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
            SDL_SetRenderDrawColor(renderer, 170, 35, 35, 255);
        } else {
            SDL_SetRenderDrawColor(renderer, 30, 130, 180, 255);
        }
        SDL_RenderFillRect(renderer, &btn_ok);
        SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
        SDL_RenderDrawRect(renderer, &btn_ok);
        SDL_Rect highlight_inner = { 426, 173, 118, 34 };
        SDL_RenderDrawRect(renderer, &highlight_inner);

        std::string ok_text = (confirm_dialog_type == CONFIRM_DELETE_GAME) ? "XÓA" : "ĐÓNG";
        draw_string_centered(renderer, ok_text, 485, 182, 2, gold);
    } else {
        SDL_SetRenderDrawColor(renderer, 40, 50, 70, 255);
        SDL_RenderFillRect(renderer, &btn_ok);
        SDL_SetRenderDrawColor(renderer, 80, 100, 130, 255);
        SDL_RenderDrawRect(renderer, &btn_ok);

        std::string ok_text = (confirm_dialog_type == CONFIRM_DELETE_GAME) ? "XÓA" : "ĐÓNG";
        draw_string_centered(renderer, ok_text, 485, 182, 2, white);
    }

    if (confirm_selected_option == 0) {
        SDL_SetRenderDrawColor(renderer, 60, 90, 130, 255);
        SDL_RenderFillRect(renderer, &btn_cancel);
        SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
        SDL_RenderDrawRect(renderer, &btn_cancel);
        SDL_Rect highlight_inner = { 426, 223, 118, 34 };
        SDL_RenderDrawRect(renderer, &highlight_inner);

        std::string cancel_text = "HỦY";
        draw_string_centered(renderer, cancel_text, 485, 232, 2, gold);
    } else {
        SDL_SetRenderDrawColor(renderer, 40, 50, 70, 255);
        SDL_RenderFillRect(renderer, &btn_cancel);
        SDL_SetRenderDrawColor(renderer, 80, 100, 130, 255);
        SDL_RenderDrawRect(renderer, &btn_cancel);

        std::string cancel_text = "HỦY";
        draw_string_centered(renderer, cancel_text, 485, 232, 2, white);
    }
}

void draw_menu_ui(SDL_Renderer* renderer) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 20, 24, 35, 200);
    SDL_RenderFillRect(renderer, NULL);

    SDL_Rect menu_box = { 30, 25, 580, 430 };
    SDL_SetRenderDrawColor(renderer, 35, 45, 65, 255);
    SDL_RenderFillRect(renderer, &menu_box);
    SDL_SetRenderDrawColor(renderer, 60, 80, 110, 255);
    SDL_RenderDrawRect(renderer, &menu_box);

    SDL_Color gold = { 255, 215, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 0, 220, 255, 255 };
    SDL_Color gray = { 180, 180, 180, 255 };

    draw_string_centered(renderer, "CẤU HÌNH HỆ THỐNG", 320, 38, 2, gold);

    if (c_menuSelectedIndex == 0) {
        SDL_Rect select_rect = { 40, 68, 560, 84 };
        SDL_SetRenderDrawColor(renderer, 55, 80, 120, 150);
        SDL_RenderFillRect(renderer, &select_rect);
        SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
        SDL_RenderDrawRect(renderer, &select_rect);
    } else {
        SDL_Rect select_rect = { 40, 68, 560, 84 };
        SDL_SetRenderDrawColor(renderer, 45, 55, 75, 255);
        SDL_RenderFillRect(renderer, &select_rect);
        SDL_SetRenderDrawColor(renderer, 60, 75, 100, 255);
        SDL_RenderDrawRect(renderer, &select_rect);
    }

    SDL_Rect clip_rect = { 45, 68, 550, 84 };
    SDL_RenderSetClipRect(renderer, &clip_rect);

    int icon_size = 64;
    int icon_spacing = 80;
    int center_x = 320;
    int start_x = center_x - (c_switcherIndex * icon_spacing) - icon_size / 2;
    int icon_y = 78;

    for (int i = 0; i <= c_sessionCount; i++) {
        int x = start_x + i * icon_spacing;
        
        if (i == c_switcherIndex) {
            SDL_Rect icon_border = { x - 4, icon_y - 4, icon_size + 8, icon_size + 8 };
            if (c_menuSelectedIndex == 0) {
                SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
            }
            SDL_RenderDrawRect(renderer, &icon_border);
            SDL_Rect inner_border = { x - 3, icon_y - 3, icon_size + 6, icon_size + 6 };
            SDL_RenderDrawRect(renderer, &inner_border);
        }

        if (i == 0) {
            SDL_SetRenderDrawColor(renderer, 50, 70, 95, 255);
            SDL_Rect dest_rect = { x, icon_y, icon_size, icon_size };
            SDL_RenderFillRect(renderer, &dest_rect);
            SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
            SDL_RenderDrawRect(renderer, &dest_rect);
            
            draw_string_centered(renderer, "+", x + icon_size / 2, icon_y + (icon_size - 16) / 2, 2, white);
        } else {
            int sess_idx = i - 1;
            SDL_Rect dest_rect = { x, icon_y, icon_size, icon_size };
            if (sess_idx < (int)c_sessionTextures.size() && c_sessionTextures[sess_idx] != nullptr) {
                SDL_RenderCopy(renderer, c_sessionTextures[sess_idx], NULL, &dest_rect);
            } else {
                SDL_SetRenderDrawColor(renderer, 75, 85, 105, 255);
                SDL_RenderFillRect(renderer, &dest_rect);
                SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
                SDL_RenderDrawRect(renderer, &dest_rect);

                std::string label = "";
                if (sess_idx < (int)c_sessionNames.size()) {
                    label = c_sessionNames[sess_idx];
                } else {
                    label = "G" + std::to_string(sess_idx + 1);
                }
                if (label.length() > 3) label = label.substr(0, 3);
                draw_string_centered(renderer, label, x + icon_size / 2, icon_y + (icon_size - 16) / 2, 1, white);
            }
        }
    }
    SDL_RenderSetClipRect(renderer, NULL);

    if (c_switcherIndex == 0) {
        std::string sel_game_name = "CHẠY GAME MỚI (+)";
        draw_string_centered(renderer, sel_game_name, 320, 158, 1, cyan);
    } else {
        int sess_idx = c_switcherIndex - 1;
        if (sess_idx >= 0 && sess_idx < (int)c_sessionNames.size()) {
            std::string sel_game_name = c_sessionNames[sess_idx];
            draw_string_centered(renderer, sel_game_name, 320, 158, 1, cyan);
        }
    }

    std::string rotation_str = std::to_string(c_rotation * 90) + " độ";
    char speed_buf[32];
    if (c_speedMultiplier == (int)c_speedMultiplier) {
        sprintf(speed_buf, "x%d", (int)c_speedMultiplier);
    } else {
        sprintf(speed_buf, "x%.1f", c_speedMultiplier);
    }
    std::string speed_str = speed_buf;
    std::string resolution_str = RESOLUTION_PRESETS[c_resolutionIndex].label;
    std::string quality_str = (c_scaleQuality == 1) ? "Bật" : "Tắt";
    std::string showkey_str = c_showKey ? "Bật" : "Tắt";
    std::string showfps_str = (c_showFpsPosition > 0) ? ("Vị trí " + std::to_string(c_showFpsPosition)) : "Tắt";
    std::string runinbg_str = c_runInBackground ? "Bật" : "Tắt";

    struct MenuItem {
        std::string label;
        std::string value;
    };

    MenuItem items[] = {
        { "", "" },
        { "Tốc độ game", speed_str },
        { "Độ phân giải", resolution_str },
        { "Xoay màn hình", rotation_str },
        { "Mượt hình ảnh", quality_str },
        { "Hiển thị mã phím", showkey_str },
        { "Hiển thị FPS", showfps_str },
        { "Chạy ẩn dưới nền", runinbg_str },
        { "Thiết lập bàn phím", "[Nhấn Start]" }
    };

    int start_y = 175;
    int row_height = 27;
    for (int i = 1; i <= 8; i++) {
        int y = start_y + (i - 1) * row_height;
        if (i == c_menuSelectedIndex) {
            SDL_Rect select_rect = { 40, y - 4, 560, row_height };
            SDL_SetRenderDrawColor(renderer, 55, 80, 120, 255);
            SDL_RenderFillRect(renderer, &select_rect);
            SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
            SDL_RenderDrawRect(renderer, &select_rect);
            
            draw_string(renderer, items[i].label, 60, y, 2, gold);
            draw_string(renderer, "<" + items[i].value + ">", 380, y, 2, cyan);
        } else {
            draw_string(renderer, items[i].label, 60, y, 2, white);
            draw_string(renderer, items[i].value, 380, y, 2, white);
        }
    }

    if (c_menuSelectedIndex == 0 && c_switcherIndex > 0) {
        draw_string_centered(renderer, "Select/B: Tắt | X: Đóng game | Start: Xong", 320, 425, 1, gray);
    } else {
        draw_string_centered(renderer, "Select/B: Tắt | Start: Xong", 320, 425, 1, gray);
    }

    draw_confirm_dialog(renderer);
}

void draw_new_game_menu_ui(SDL_Renderer* renderer) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 20, 24, 35, 200);
    SDL_RenderFillRect(renderer, NULL);

    SDL_Rect menu_box = { 30, 25, 580, 430 };
    SDL_SetRenderDrawColor(renderer, 35, 45, 65, 255);
    SDL_RenderFillRect(renderer, &menu_box);
    SDL_SetRenderDrawColor(renderer, 60, 80, 110, 255);
    SDL_RenderDrawRect(renderer, &menu_box);

    SDL_Color gold = { 255, 215, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 0, 220, 255, 255 };
    SDL_Color gray = { 180, 180, 180, 255 };

	std::string dir_name = c_rootPath.empty() ? "" : c_rootPath.substr(c_rootPath.substr(0, c_rootPath.length() - 1).find_last_of('/'));
    draw_string(renderer, "CHẠY GAME MỚI: "+dir_name, 40, 40, 2, gold);
    draw_string(renderer, "D-Pad: Chọn | A: Chạy | X: Xóa | Y: Chuyển | Select/B: Trở lại", 80, 65, 1, gray);

    SDL_Rect clip_rect = { 40, 85, 560, 310 };
    SDL_RenderSetClipRect(renderer, &clip_rect);

    int icon_size = 64;
    int col_spacing = 88;
    int row_spacing = 88;
    int num_cols = 6;
    int grid_start_x = 68;
    int grid_start_y = 95;

    int selected_row = 0;
    if (new_game_files.size() > 0) {
        selected_row = selected_new_game_idx / num_cols;
    }
    int scroll_row = 0;
    if (selected_row >= 3) {
        scroll_row = selected_row - 2;
    }

    for (int i = 0; i < (int)new_game_files.size(); i++) {
        int col = i % num_cols;
        int row = i / num_cols;
        
        int x = grid_start_x + col * col_spacing;
        int y = grid_start_y + (row - scroll_row) * row_spacing;

        bool is_visible = (y + icon_size >= 85 && y <= 395);

        if (is_visible && i < (int)new_game_textures.size()) {
            if (new_game_textures[i] == nullptr) {
                std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + new_game_names[i] + ".bmp";
                if (!new_game_icon_requested[i]) {
                    SDL_Surface* bmp = SDL_LoadBMP(bmp_path.c_str());
                    if (bmp) {
                        SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
                        new_game_textures[i] = SDL_CreateTextureFromSurface(renderer, bmp);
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
                                SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
                                new_game_textures[i] = SDL_CreateTextureFromSurface(renderer, bmp);
                                SDL_FreeSurface(bmp);
                            }
                        }
                    }
                }
            }
        }

        if (i == selected_new_game_idx) {
            SDL_Rect icon_border = { x - 4, y - 4, icon_size + 8, icon_size + 8 };
            SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
            SDL_RenderDrawRect(renderer, &icon_border);
            SDL_Rect inner_border = { x - 3, y - 3, icon_size + 6, icon_size + 6 };
            SDL_RenderDrawRect(renderer, &inner_border);
        }

        SDL_Rect dest_rect = { x, y, icon_size, icon_size };
        if (i < (int)new_game_textures.size() && new_game_textures[i] != nullptr) {
            SDL_RenderCopy(renderer, new_game_textures[i], NULL, &dest_rect);
        } else {
            SDL_SetRenderDrawColor(renderer, 75, 85, 105, 255);
            SDL_RenderFillRect(renderer, &dest_rect);
            SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
            SDL_RenderDrawRect(renderer, &dest_rect);

            std::string label = new_game_names[i];
            if (label.length() > 3) label = label.substr(0, 3);
            draw_string_centered(renderer, label, x + icon_size / 2, y + (icon_size - 16) / 2, 1, white);
        }

        bool is_running = false;
        for (const auto& sess_name : c_sessionNames) {
            if (sess_name == new_game_names[i]) {
                is_running = true;
                break;
            }
        }
        if (is_running) {
            int box_x = x + 2;
            int box_y = y + 2;
            int box_size = 20;
            
            SDL_Rect play_bg = { box_x, box_y, box_size, box_size };
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 180);
            SDL_RenderFillRect(renderer, &play_bg);
            
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 180);
            SDL_RenderDrawRect(renderer, &play_bg);
            
            int cx = box_x + box_size / 2;
            int cy = box_y + box_size / 2;
            
            SDL_SetRenderDrawColor(renderer, 0, 255, 128, 255);
            for (int px = cx - 3; px <= cx + 4; px++) {
                float t = (px - (cx - 3)) / 7.0f;
                int half_h = (int)(4.0f * (1.0f - t));
                SDL_RenderDrawLine(renderer, px, cy - half_h, px, cy + half_h);
            }
        }
    }
    SDL_RenderSetClipRect(renderer, NULL);

    if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_names.size()) {
        std::string sel_game_name = new_game_names[selected_new_game_idx];
        draw_string_centered(renderer, sel_game_name, 320, 405, 1, cyan);
    }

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

void update_crosshair()
{
	float deadzone = 4000.0f;
	float rx = 0.0f;
	float ry = 0.0f;

	if (fabs(rjoy_axis_x) > deadzone) {
		float sign = (rjoy_axis_x > 0) ? 1.0f : -1.0f;
		rx = sign * (fabs(rjoy_axis_x) - deadzone) / (32767.0f - deadzone);
	}
	if (fabs(rjoy_axis_y) > deadzone) {
		float sign = (rjoy_axis_y > 0) ? 1.0f : -1.0f;
		ry = sign * (fabs(rjoy_axis_y) - deadzone) / (32767.0f - deadzone);
	}

	if (rx != 0.0f || ry != 0.0f) {
		crosshair_visible = true;
		last_crosshair_activity_time = SDL_GetTicks();

		float speed = 6.0f;
		cursor_x += rx * speed;
		cursor_y += ry * speed;

		if (cursor_x < 0.0f) cursor_x = 0.0f;
		if (cursor_y < 0.0f) cursor_y = 0.0f;
		if (source_width > 0 && cursor_x >= (float)source_width) cursor_x = (float)(source_width - 1);
		if (source_height > 0 && cursor_y >= (float)source_height) cursor_y = (float)(source_height - 1);

		if (touch_pressed) {
			sendTouchEvent((int)cursor_x, (int)cursor_y, true);
		}
	} else {
		if (crosshair_visible && !touch_pressed && (SDL_GetTicks() - last_crosshair_activity_time > 5000)) {
			crosshair_visible = false;
		}
	}
}

void drawFrame(unsigned char *frame, SDL_Texture *mTexture,size_t pitch, SDL_Rect *dest, int interFrame = 16)
{
	last_time = SDL_GetTicks();

	SDL_RenderClear(mRenderer);
	SDL_UpdateTexture(mTexture, NULL, frame, pitch);
	SDL_RenderCopy(mRenderer, mTexture, NULL, dest);

	if (vk_active) {
		int vx = dest ? dest->x : 0;
		int vy = dest ? dest->y : 0;
		int vw = (dest && dest->w > 0) ? dest->w : display_width;
		int vh = (dest && dest->h > 0) ? dest->h : display_height;
		if (vw <= 0) vw = 640;
		if (vh <= 0) vh = 480;
		draw_keyboard(mRenderer, vx, vy, vw, vh);
	}

	draw_fps_crosshair(mRenderer, dest);

	SDL_RenderPresent(mRenderer);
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
    SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
	
	SDL_RenderClear(mRenderer);
	SDL_RenderPresent(mRenderer);
}

void startStreaming()
{
	size_t pitch = source_width * sizeof(char) * BYTES;
	SDL_Rect dest = getDestinationRect(source_width, source_height);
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
			selected_new_game_idx = 0;
			new_game_menu_active = true;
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
		}

		if (hotkey_pressed && !hotkey_triggered_menu) {
			if (SDL_GetTicks() - hotkey_press_time >= 1000) {
				if (menu_active) {
					cancel_and_close_menu();
				} else {
					open_menu();
				}
				hotkey_triggered_menu = true;
			}
		}

		if (menu_active) {
			SDL_RenderClear(mRenderer);
			if (new_game_menu_active) {
				draw_new_game_menu_ui(mRenderer);
			} else {
				draw_menu_ui(mRenderer);
			}
			SDL_RenderPresent(mRenderer);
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

		int header_state = readExactTimeout(header, 8, 16);
		if (header_state == 0) {
			if (vk_active && frame != nullptr) {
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
				}

				cursor_x = source_width / 2.0f;
				cursor_y = source_height / 2.0f;

				if (mTexture) {
					SDL_DestroyTexture(mTexture);
				}
				mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
				pitch = source_width * sizeof(char) * BYTES;
				dest = getDestinationRect(source_width, source_height);

				delete[] frame;
				num_chars = source_width * source_height * BYTES;
				frame = new unsigned char[num_chars];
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
		while(SDL_PollEvent(&event))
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
							SDL_Event sub_event = event;
							sub_event.type = now_pressed ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
							sub_event.jbutton.button = btn;
							sub_event.jbutton.state = now_pressed ? SDL_PRESSED : SDL_RELEASED;
							
							j_btn = btn;
							joyButtons[btn].isPressed = now_pressed;

							key = btn;
							if (key != M_select && sub_event.type == SDL_JOYBUTTONDOWN) {
								hotkey_pressed = false;
							}

							if (menu_active) {
								if (sub_event.type == SDL_JOYBUTTONDOWN) {
									Uint32 now_ticks = SDL_GetTicks();
									if (now_ticks - last_menu_input_time >= 130) {
										last_menu_input_time = now_ticks;
										if (confirm_dialog_type != CONFIRM_NONE) {
											if (key == M_UP || key == M_LEFT) confirm_selected_option = 1;
											else if (key == M_DOWN || key == M_RIGHT) confirm_selected_option = 0;
											else if (key == M_B || key == M_select) confirm_dialog_type = CONFIRM_NONE;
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
											if (key == M_UP) c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 9) % 9;
											else if (key == M_DOWN) c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 9;
											else if (key == M_LEFT) handle_menu_change(false);
											else if (key == M_RIGHT) handle_menu_change(true);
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
						j_btn=event.jbutton.button;
						joyButtons[j_btn].isPressed = (event.jbutton.state == SDL_PRESSED); 
					}
				
					key = event.jbutton.button;
					if (key != M_select && event.type == SDL_JOYBUTTONDOWN) {
						hotkey_pressed = false;
					}

					if (key == M_select && M_select >= 0) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							mod = 1;
							if (menu_active) {
								request_cancel_menu = true;
							} else {
								hotkey_pressed = true;
								hotkey_press_time = SDL_GetTicks();
								hotkey_triggered_menu = false;
							}
						} else if (event.type == SDL_JOYBUTTONUP) {
							mod = 0;
							if (hotkey_pressed) {
								hotkey_pressed = false;
							}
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
								if (key == M_UP || key == M_LEFT) {
									confirm_selected_option = 1;
								} else if (key == M_DOWN || key == M_RIGHT) {
									confirm_selected_option = 0;
								} else if (key == M_B || key == M_select) {
									confirm_dialog_type = CONFIRM_NONE;
								} else if (key == M_A || key == M_start) {
									if (confirm_selected_option == 0) {
										confirm_dialog_type = CONFIRM_NONE;
									} else {
										if (confirm_dialog_type == CONFIRM_CLOSE_GAME) {
											if (confirm_target_idx >= 0 && confirm_target_idx < (int)c_sessionNames.size()) {
												sendCommandToJava(0x0E, confirm_target_idx);
												c_sessionNames.erase(c_sessionNames.begin() + confirm_target_idx);
												if (confirm_target_idx < (int)c_sessionTextures.size()) {
													if (c_sessionTextures[confirm_target_idx]) {
														SDL_DestroyTexture(c_sessionTextures[confirm_target_idx]);
													}
													c_sessionTextures.erase(c_sessionTextures.begin() + confirm_target_idx);
												}
												c_sessionCount = (int)c_sessionNames.size();
												if (c_switcherIndex > c_sessionCount) {
													c_switcherIndex = c_sessionCount;
												}
											}
										} else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
											if (confirm_target_idx >= 0 && confirm_target_idx < (int)new_game_files.size()) {
												sendCommandToJava(0x0F, confirm_target_idx);
												std::string jar_path = new_game_files[confirm_target_idx];
												std::string game_name = new_game_names[confirm_target_idx];
												remove(jar_path.c_str());
												std::string bmp_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + game_name + ".bmp";
												remove(bmp_path.c_str());
												std::string png_path = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + game_name + ".png";
												remove(png_path.c_str());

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
										}
										confirm_dialog_type = CONFIRM_NONE;
									}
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
										sendCommandToJava(0x0C, selected_new_game_idx);
										new_game_menu_active = false;
										request_apply_menu = true;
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
									request_back_to_main_menu = true;
								}
							} else {
								if (key == M_UP) {
									c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 9) % 9;
								} else if (key == M_DOWN) {
									c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 9;
								} else if (key == M_LEFT) {
									handle_menu_change(false);
								} else if (key == M_RIGHT) {
									handle_menu_change(true);
								} else if (key == M_start) {
									if (c_menuSelectedIndex == 8) {
										request_apply_menu = true;
										sendCommandToJava(0x0A, 0);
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
									} else if (c_menuSelectedIndex == 8) {
										request_apply_menu = true;
										sendCommandToJava(0x0A, 0);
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
							if (move_game_dialog_active) {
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
										sendCommandToJava(0x0C, selected_new_game_idx);
										new_game_menu_active = false;
										request_apply_menu = true;
									}
								} else if (key == SDLK_y || key == SDLK_LALT) {
									if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_files.size()) {
										open_move_game_dialog(selected_new_game_idx);
									}
								} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
									request_back_to_main_menu = true;
								}
							} else {
								if (key == SDLK_UP) {
									c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 8) % 8;
								} else if (key == SDLK_DOWN) {
									c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 8;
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
									} else if (c_menuSelectedIndex == 7) {
										request_apply_menu = true;
										sendCommandToJava(0x0A, 0);
									} else {
										request_apply_menu = true;
									}
								} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
									request_cancel_menu = true;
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
			fflush(stderr);
		}
		
		if(!capturing)
		{
			break;
		}
		
		tick();
		LimitFrameRate();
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

int sdl2_core_main(int argc, char* argv[], const DeviceConfig& config)
{
	setup_crash_signals();
	g_config = config;
	defaultKeymap();

	int scale_quality = 0;
	if(argc >= 3)
	{
		source_width = atoi(argv[1]);
		source_height = atoi(argv[2]);
		if(argc >= 4)
		{
			scale_quality = atoi(argv[3]);
			c_scaleQuality = scale_quality;
		}
		if(argc >= 5)
		{
			c_rotation = atoi(argv[4]);
			rotate = c_rotation;
		}
		else {
			c_rotation = g_config.default_rotation;
			rotate = c_rotation;
		}
		if(argc >= 6)
		{
			c_speedMultiplier = atof(argv[5]);
		}
		if(argc >= 7)
		{
			c_showKey = (atoi(argv[6]) == 1);
		}
		if(argc >= 8)
		{
			c_showFpsPosition = atoi(argv[7]);
		}
		if(argc >= 9)
		{
			c_runInBackground = (atoi(argv[8]) == 1);
		}
		if(argc >= 10)
		{
			c_sessionIndex = atoi(argv[9]);
			if (c_sessionIndex < 0) c_sessionIndex = 0;
		}
		if(argc >= 11)
		{
			c_sessionCount = atoi(argv[10]);
			if (c_sessionCount < 1) c_sessionCount = 1;
		}
		if(argc >= 12)
		{
			c_sessionNames.clear();
			std::string names_str = argv[11];
			std::stringstream ss(names_str);
			std::string name;
			while (std::getline(ss, name, '|')) {
				c_sessionNames.push_back(name);
			}
		}

		display_width = (g_config.screen_width > 0) ? g_config.screen_width : 640;
		display_height = (g_config.screen_height > 0) ? g_config.screen_height : 480;
	}
	else{
		log_sdl_crash("Argument Error", "Too few arguments provided to sdl_interface (argc < 3).");
		exit(0);
	}
	
	loadConfig();
	init(scale_quality);
	initButtonStates();
	
	if (pthread_create(&t_capturing, 0, &startCapturing, NULL))
	{
		std::cout << "Unable to start thread, exiting ..." << std::endl;
		log_sdl_crash("Thread Creation Failed", "Unable to start video capture pthread.");
		SDL_Quit();
		return 1;
	}

	startStreaming();
	pthread_join(t_capturing, NULL);
	SDL_ShowCursor(false);
	SDL_Quit();
	return 0;
}
