/*
Anbu, an interface between FreeJ2ME emulator and SDL2
Authors:
	Anbu        Saket Dandawate (hex @ retropie)
	FreeJ2ME    D. Richardson (recompile @ retropie)
	
To compile : g++ -std=c++11 -lSDL2 -lpthread -lfreeimage -o anbu anbu.cpp
*/

#include <iostream>
#include <vector>
#include <sstream>
#include <pthread.h>
#include <SDL2/SDL.h>
#include <sys/select.h>
#include "cJSON.h"
#include "font8x8.h"
#include <dirent.h>
#include <algorithm>
#include <sys/stat.h>

#define M_A 3
#define M_B 4
#define M_Y 5
#define M_X 6
#define BYTES 2
#define M_select 9
#define M_start 10
#define M_L 7


#define M_L2 13
#define M_R 8
#define M_R2 14
#define M_UP 0x11
#define M_DOWN 0x12
#define M_LEFT 0x13
#define M_RIGHT 0x14
#define M_QUIT2 0x10
#define M_VolP 2
#define M_VolS 1


int KEY_LEFT=M_Y;
int KEY_RIGHT=M_A;
int KEY_OK=M_X;
int KEY_STAR=M_select;
int KEY_POUND=M_start;
int KEY_1=M_L;
int KEY_3=M_R;
int KEY_7=M_L2;
int KEY_9=M_R2;
int KEY_0=M_B;

pthread_t t_capturing;

int angle = 0;
//原始游戏画面大小
int source_width = 0, source_height = 0;
//屏幕大小
int display_width = 0, display_height = 0;


unsigned int last_time = 0;

bool capturing = true;
int rotate=0;
int overlay_scale=2;

SDL_Renderer *mRenderer;
SDL_Texture *mTexture;
SDL_Texture *romTexture;
SDL_Texture *mBackground;//暂未使用
SDL_Texture *mOverlay;
SDL_Texture *romOverlay;
SDL_Window *mWindow;

SDL_Joystick *g_joystick=NULL;


short joymouseX = 0;
short joymouseY = 0;
bool use_mouse = 0;
// mouse cursor image
unsigned char joymouseImage[374] =
{
	0,0,0,0,0,1,1,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,1,2,2,1,0,0,0,0,0,0,0,0,0,
	0,0,0,0,1,2,2,1,0,0,0,0,0,0,0,0,0,
	0,0,0,0,1,2,2,1,0,0,0,0,0,0,0,0,0,
	0,0,0,0,1,2,2,1,1,1,0,0,0,0,0,0,0,
	0,0,0,0,1,2,2,1,2,2,1,1,1,0,0,0,0,
	0,0,0,0,1,2,2,1,2,2,1,2,2,1,1,0,0,
	0,0,0,0,1,2,2,1,2,2,1,2,2,1,2,1,0,
	1,1,1,0,1,2,2,1,2,2,1,2,2,1,2,2,1,
	1,2,2,1,1,2,2,2,2,2,2,2,2,1,2,2,1,
	1,2,2,2,1,2,2,2,2,2,2,2,2,2,2,2,1,
	0,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,
	0,0,1,2,2,2,2,2,2,2,2,2,2,2,2,2,1,
	0,0,1,2,2,2,2,2,2,2,2,2,2,2,2,2,1,
	0,0,0,1,2,2,2,2,2,2,2,2,2,2,2,2,1,
	0,0,0,1,2,2,2,2,2,2,2,2,2,2,2,1,0,
	0,0,0,0,1,2,2,2,2,2,2,2,2,2,2,1,0,
	0,0,0,0,1,2,2,2,2,2,2,2,2,2,2,1,0,
	0,0,0,0,0,1,2,2,2,2,2,2,2,2,1,0,0,
	0,0,0,0,0,1,2,2,2,2,2,2,2,2,1,0,0,
	0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0
};

#define KEYHOLD_TIMER_FIRST   12
#define KEYHOLD_TIMER         3

#define REPEAT_INTERVAL 200 // 毫秒，按键重复间隔
#define SDL_JOYSTICK_BUTTON_MAX 30 
  
typedef struct {  
    bool isPressed;  
    uint32_t m_timer; // 帧为单位  
} JoyButtonState;  
  
// 假设你有足够的JoyButtonState数组来追踪所有按钮  
JoyButtonState joyButtons[SDL_JOYSTICK_BUTTON_MAX];  
  
// 初始化所有按钮为未按下状态  
void initButtonStates() {  
    for (int i = 0; i < SDL_JOYSTICK_BUTTON_MAX; ++i) {  
        joyButtons[i].isPressed = false;  
        //joyButtons[i].m_timer = 0;  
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

// ============================================================
// Virtual Keyboard (C++ SDL2 implementation)
// ============================================================

// State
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

// Key layouts (4 rows, null-terminated)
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

// Poll /tmp/freej2me_kb written by Java VirtualKeyboard.setActive()
static void vk_poll_state() {
    uint32_t now = SDL_GetTicks();
    if (now - vk_last_poll < 50) return; // 20 Hz
    vk_last_poll = now;
    FILE* f = fopen("/tmp/freej2me_kb", "r");
    if (!f) return;
    int val = 0;
    fscanf(f, "%d", &val);
    fclose(f);
    bool new_active = (val == 1);
    if (new_active && !vk_active) {
        // keyboard just became active — reset position & mode
        vk_row = 0; vk_col = 0; vk_mode = VK_MODE_LOWER;
    }
    vk_active = new_active;
}

// Send keyboard character to Java via binary protocol (case 3 = 0x30)
static void sendKbChar(char c) {
    unsigned char bytes[5];
    bytes[0] = 0x30; // keyboard char mode
    bytes[1] = (unsigned char)c;
    bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    fwrite(&bytes, sizeof(char), 5, stderr);
    fflush(stderr);
}

// Send keyboard action to Java via binary protocol (case 4 = 0x40)
// action: 0=DEL, 1=OK, 2=SHOW, 3=HIDE
static void sendKbAction(int action) {
    unsigned char bytes[5];
    bytes[0] = 0x40;
    bytes[1] = (unsigned char)action;
    bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    fwrite(&bytes, sizeof(char), 5, stderr);
    fflush(stderr);
}

// Font pixel dimensions for font8x8 (each char is 8x8 pixels)
#define VK_FONT_W 8
#define VK_FONT_H 8
#define VK_FONT_SCALE 2   // scale factor: each pixel → 2x2 SDL rect

// Helper function to get relative key weight
static float get_key_weight(const char* label) {
    if (!label) return 1.0f;
    if (strcmp(label, "Space") == 0) return 2.4f;
    if (strcmp(label, "Shift") == 0) return 1.5f;
    if (strcmp(label, "OK") == 0)    return 1.6f;
    if (strcmp(label, "<-") == 0)    return 1.5f;
    return 1.0f;
}

// Draw a string using draw_string from font8x8.h with specified scale
static int vk_draw_string(SDL_Renderer* r, const char* s, int x, int y, int scale, SDL_Color col) {
    draw_string(r, std::string(s), x, y, scale, col);
    return (int)strlen(s) * VK_FONT_W * scale;
}

// String width in pixels
static int vk_string_width(const char* s, int scale) {
    return (int)strlen(s) * VK_FONT_W * scale;
}

// Draw the full keyboard overlay onto the renderer (bottom half of display)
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

    // 1. Semi-transparent dark slate background
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 16, 20, 30, 245);
    SDL_Rect bg = {kb_x, kb_y, kb_w, kb_h};
    SDL_RenderFillRect(renderer, &bg);

    // 2. Header Bar
    SDL_SetRenderDrawColor(renderer, 26, 32, 48, 250);
    SDL_Rect header_bg = {kb_x, kb_y, kb_w, header_h};
    SDL_RenderFillRect(renderer, &header_bg);

    // Header top border accent
    SDL_SetRenderDrawColor(renderer, 0, 140, 240, 220); // Vibrant blue top line
    SDL_RenderDrawLine(renderer, kb_x, kb_y, kb_x + kb_w, kb_y);

    SDL_SetRenderDrawColor(renderer, 50, 60, 85, 200);
    SDL_RenderDrawLine(renderer, kb_x, grid_y - 1, kb_x + kb_w, grid_y - 1);

    // Header Status Badge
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

    // Header Control Hints (Right aligned, scale 1)
    const char* hints = "(A)Select  (X)Shift  (B)Del  (OK)Done";
    int hints_w = vk_string_width(hints, 1);
    vk_draw_string(renderer, hints, kb_x + kb_w - hints_w - 10, kb_y + 8, 1, dim);

    // 3. Render Keys Grid with Weighted Widths
    for (int row = 0; row < num_rows; row++) {
        const char** keys = get_vk_row(row);
        int ncols = count_vk_row(row);
        if (ncols == 0) continue;

        // Calculate total weight for this row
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

            // Colors
            SDL_Color bg_c, border_c, txt_c;

            if (selected) {
                // Highlighted Key: Glowing Electric Blue
                bg_c     = {0, 130, 240, 255};
                border_c = {180, 230, 255, 255};
                txt_c    = {255, 255, 255, 255};
            } else if (isShiftKey && vk_mode == VK_MODE_UPPER) {
                // Active Shift (ABC): Bright Indigo
                bg_c     = {80, 70, 200, 240};
                border_c = {140, 130, 255, 255};
                txt_c    = white;
            } else if (isShiftKey && vk_mode == VK_MODE_SYM) {
                // Active Shift (SYM #+=): Amber Gold
                bg_c     = {200, 140, 20, 240};
                border_c = {255, 200, 80, 255};
                txt_c    = white;
            } else if (isOkKey) {
                // OK Key: Emerald Green
                bg_c     = {30, 130, 70, 230};
                border_c = {60, 180, 100, 255};
                txt_c    = green;
            } else if (isSpecial) {
                // Special Functional Keys: Soft Slate Blue
                bg_c     = {45, 52, 72, 230};
                border_c = {75, 85, 115, 200};
                txt_c    = dim;
            } else {
                // Standard Character Key: Dark Card
                bg_c     = {32, 38, 54, 220};
                border_c = {58, 68, 92, 190};
                txt_c    = white;
            }

            // Draw outer key body
            SDL_Rect keybg = {x + 2, y + 2, kw - 4, row_h - 4};
            SDL_SetRenderDrawColor(renderer, bg_c.r, bg_c.g, bg_c.b, bg_c.a);
            SDL_RenderFillRect(renderer, &keybg);

            // Inner tactile border
            SDL_SetRenderDrawColor(renderer, border_c.r, border_c.g, border_c.b, border_c.a);
            SDL_RenderDrawRect(renderer, &keybg);

            if (selected) {
                // Extra inner glow ring for selected key
                SDL_Rect keyglow = {x + 3, y + 3, kw - 6, row_h - 6};
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 160);
                SDL_RenderDrawRect(renderer, &keyglow);
            }

            // Dynamic Font Scale calculation (prevents text overflow)
            int fscale = 2; // Default scale 2
            while (fscale > 1 && (int)strlen(label) * VK_FONT_W * fscale > kw - 6) {
                fscale--;
            }

            // Draw Key Label Centered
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

// Handle D-pad navigation inside keyboard; returns true if key was consumed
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
    // X key toggles shift mode
    if (sdl_key == SDLK_x || sdl_key == SDLK_LSHIFT) {
        vk_mode = (vk_mode + 1) % 3;
        return true;
    }
    // OK / fire key → trigger selected key
    if (sdl_key == SDLK_RETURN || sdl_key == SDLK_KP_ENTER) {
        const char* label = get_vk_row(vk_row)[vk_col];
        if (!label) return true;
        if (strcmp(label, "<-") == 0) {
            sendKbAction(0); // DEL
        } else if (strcmp(label, "Shift") == 0) {
            vk_mode = (vk_mode + 1) % 3; // Cycle LOWER -> UPPER -> SYM
        } else if (strcmp(label, "Space") == 0) {
            sendKbChar(' ');
        } else if (strcmp(label, "OK") == 0) {
            sendKbAction(1); // OK → close
            vk_active = false;
        } else if (strlen(label) == 1) {
            sendKbChar(label[0]);
            if (vk_mode == VK_MODE_UPPER) {
                vk_mode = VK_MODE_LOWER; // Auto-unshift after one capital letter
            }
        }
        return true;
    }
    return false; // let other keys (SoftL/R) pass through
}


// Limit FPS to avoid high CPU load, use when v-sync isn't available
void LimitFrameRate()
{
    const int refreshDelay = 16666;//1000000 / 60;
    uint32_t tc = SDL_GetTicks() * 1000;
    uint32_t v = 0;
    if (frameDeadline > tc)
    {
        v = tc % refreshDelay;
        SDL_Delay(v / 1000 + 1); // ceil
    }
    frameDeadline = tc + v + refreshDelay;
}

uint32_t btn2keycode(uint32_t btn)
{
	switch(btn)
	{
		case M_UP:
			return SDLK_UP;
		case M_DOWN:
			return SDLK_DOWN;
		case M_LEFT:
			return SDLK_LEFT;
		case M_RIGHT:
			return SDLK_RIGHT;
	}
	return 0;
}

void tick()
{
	if(j_btn>=M_UP && j_btn<=M_RIGHT)
	{
		//const bool held = joyButtons[j_btn].isPressed;
		if (joyButtons[j_btn].isPressed)
		{
			if (m_timer)
			{
				--m_timer;
				if (!m_timer)
				{
					// Timer continues
					m_timer = KEYHOLD_TIMER;
					// Trigger!
					SDL_Event event;
					event.type = SDL_KEYDOWN;
					event.key.keysym.sym=btn2keycode(j_btn);
					
					event.key.state = SDL_PRESSED;
					
					SDL_PushEvent(&event);
					
				}
			}
			else
			{
				// Start timer
				m_timer = KEYHOLD_TIMER_FIRST;
			}
		}
		else
		{
			// Stop timer if running
			if (m_timer)
				m_timer = 0;
		}
	}
	
	
}

void sendKey(int key, bool pressed)
{
	unsigned char bytes [5];
	bytes[0] = (char) (use_mouse << 4) | pressed;
	
	if(use_mouse)
	{
		bytes[1] = (char) (joymouseX >> 8 & 0xFF);
		bytes[2] = (char) (joymouseX & 0xFF);
		bytes[3] = (char) (joymouseY >> 8 & 0xFF);
		bytes[4] = (char) (joymouseY & 0xFF);
	}
	else
	{
		bytes[1] = (char) (key >> 24 & 0xFF);
		bytes[2] = (char) (key >> 16 & 0xFF);
		bytes[3] = (char) (key >> 8 & 0xFF);
		bytes[4] = (char) (key & 0xFF);
	}
	
	//std::cout<<"sendkey:"<<key<<" pressed:"<<pressed<<std::endl;
	
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
}

void sendCommandToJava(unsigned char cmd_id, int value)
{
	unsigned char bytes [5];
	bytes[0] = 0x20; // 0x20 indicates Command Mode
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


//实际显示区域
SDL_Rect getDestinationRect(int source_width,int source_height)
{
	double scale= std::min( (double) display_width/source_width, (double) display_height/source_height );
	int w = source_width * scale, h = source_height * scale;
	
	printf("区域:%d %d %d %d \n", (display_width - w )/2, (display_height - h)/2, w, h );
	
	return { (display_width - w )/2, (display_height - h)/2, w, h };
}

bool updateFrame(size_t num_chars, unsigned char* buffer, FILE* input = stdin)
{
	int read_count = fread(buffer, sizeof(char), num_chars, input);
	return read_count == num_chars;
}

int updateFrameTimeout(size_t num_chars, unsigned char* buffer, int timeout_ms)
{
	int fd = fileno(stdin);
	fd_set fds;
	FD_ZERO(&fds);
	FD_SET(fd, &fds);
	
	struct timeval tv;
	tv.tv_sec = timeout_ms / 1000;
	tv.tv_usec = (timeout_ms % 1000) * 1000;
	
	int ret = select(fd + 1, &fds, NULL, NULL, &tv);
	if (ret > 0) {
		int read_count = fread(buffer, sizeof(char), num_chars, stdin);
		if (read_count == num_chars) {
			return 1; // Success
		}
		return -1; // EOF or read error
	}
	return 0; // Timeout
}


void rot(unsigned char* src,unsigned char*dest,int w,int h)
{
	for (int i = 0; i < w; i++)
	{
		for (int j = 0; j < h; j++)
		{
			dest[i*h*BYTES+j*BYTES]=src[j*w*BYTES+(w-i)*BYTES];
			dest[i*h*BYTES+j*BYTES+1]=src[j*w*BYTES+(w-i)*BYTES+1];
		}
	}
}

void rot2(unsigned char* src,unsigned char*dest,int w,int h)
{
	for (int i = 0; i < w; i++)
	{
		for (int j = 0; j < h; j++)
		{
			dest[(w-i-1)*h*BYTES+j*BYTES]=src[(h-j-1)*w*BYTES+(w-i)*BYTES];
			dest[(w-i-1)*h*BYTES+j*BYTES+1]=src[(h-j-1)*w*BYTES+(w-i)*BYTES+1];
			
		}
	}
}

// --- Menu State and UI Drawing in C++ ---
bool menu_active = false;
static Uint32 last_menu_input_time = 0;
int c_menuSelectedIndex = 0;
int c_rotation = 0;
float c_speedMultiplier = 1.0f;
int c_scaleQuality = 0;
bool c_showKey = false;
int c_showFpsPosition = 0;
bool c_runInBackground = false;
int c_sessionIndex = 0;
int c_sessionCount = 1;
std::vector<std::string> c_sessionNames;
std::vector<SDL_Texture*> c_sessionTextures;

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
    printf("[scan_new_games] dir: %s, total:%d\n", c_rootPath.empty() ? "/mnt/mmc/ROMS/J2ME" : c_rootPath.c_str(), (int)new_game_names.size());
    fflush(stdout);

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
        printf("[load_session_icons] Loading BMP: %s -> %s\n", bmp_path.c_str(), bmp ? "SUCCESS" : "FAILED");
        fflush(stdout);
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


// Hotkey holding variables
bool hotkey_pressed = false;
Uint32 hotkey_press_time = 0;
bool hotkey_triggered_menu = false;

// --- Original settings storage ---
int orig_rotation = 0;
float orig_speedMultiplier = 1.0f;
int orig_scaleQuality = 0;
bool orig_showKey = false;
int orig_showFpsPosition = 0;
bool orig_runInBackground = false;
int orig_sessionIndex = 0;


void open_menu() {
    read_freej2me_state();

    load_session_icons(mRenderer);

    orig_rotation = c_rotation;
    orig_speedMultiplier = c_speedMultiplier;
    orig_scaleQuality = c_scaleQuality;
    orig_showKey = c_showKey;
    orig_showFpsPosition = c_showFpsPosition;
    orig_runInBackground = c_runInBackground;
    orig_sessionIndex = c_sessionIndex;

    c_switcherIndex = c_sessionIndex + 1;
    c_menuSelectedIndex = 0;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    menu_active = true;
    sendCommandToJava(0x01, 0); // CMD_OPEN_MENU
}

void apply_and_close_menu() {
    menu_active = false;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    free_session_icons();
    free_new_game_textures();
    
    // Check what changed and send to Java
    if (c_rotation != orig_rotation) {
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
    if (c_switcherIndex > 0) {
        c_sessionIndex = c_switcherIndex - 1;
    }
    if (c_sessionIndex != orig_sessionIndex) {
        sendCommandToJava(0x08, c_sessionIndex);
    }

    sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
}

void cancel_and_close_menu() {
    menu_active = false;
    new_game_menu_active = false;
    move_game_dialog_active = false;
    free_session_icons();
    free_new_game_textures();
    
    c_rotation = orig_rotation;
    c_speedMultiplier = orig_speedMultiplier;
    c_scaleQuality = orig_scaleQuality;
    c_showKey = orig_showKey;
    c_showFpsPosition = orig_showFpsPosition;
    c_runInBackground = orig_runInBackground;
    c_sessionIndex = orig_sessionIndex;

    rotate = c_rotation;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
    
    sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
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
        case 0: // Switch session
            c_switcherIndex = (c_switcherIndex + dir + c_sessionCount + 1) % (c_sessionCount + 1);
            break;
        case 1: // Rotation
            c_rotation = (c_rotation + dir + 4) % 4;
            break;
        case 2: { // Speed
            int idx = get_closest_speed_step_index(c_speedMultiplier);
            idx += dir;
            if (idx < 0) idx = 0;
            if (idx >= NUM_SPEED_STEPS) idx = NUM_SPEED_STEPS - 1;
            c_speedMultiplier = SPEED_STEPS[idx];
            break;
        }
        case 3: // Filter (Scale Quality)
            c_scaleQuality = 1 - c_scaleQuality;
            break;
        case 4: // Show keycode
            c_showKey = !c_showKey;
            break;
        case 5: // Show FPS
            c_showFpsPosition = (c_showFpsPosition + dir + 5) % 5;
            break;
        case 6: // Run in background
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
int confirm_selected_option = 1; // 0: Huy, 1: Dong Y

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

// move_game_dialog_active declared above
int selected_folder_idx = 0;
int move_target_game_idx = -1;
std::string move_target_game_name = "";
std::vector<std::string> sibling_folder_names;
std::vector<std::string> sibling_folder_paths;

void open_move_game_dialog(int target_idx) {
    if (target_idx < 0 || target_idx >= (int)new_game_files.size()) return;

    move_target_game_idx = target_idx;
    move_target_game_name = new_game_names[target_idx];
    sibling_folder_names.clear();
    sibling_folder_paths.clear();
    selected_folder_idx = 0;

    std::string root = c_rootPath;
    if (root.empty()) {
        root = "/mnt/mmc/ROMS/J2ME";
    }
    while (root.length() > 1 && (root.back() == '/' || root.back() == '\\')) {
        root.pop_back();
    }

    std::string parent_path = ".";
    std::string current_dir_name = root;
    size_t pos = root.find_last_of("/\\");
    if (pos != std::string::npos) {
        parent_path = root.substr(0, pos);
        if (parent_path.empty()) parent_path = "/";
        current_dir_name = root.substr(pos + 1);
    }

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
                    sibling_folder_names.push_back(name);
                    sibling_folder_paths.push_back(full_path);
                }
            }
        }
        closedir(dir);
    }

    std::vector<std::pair<std::string, std::string>> paired;
    for (size_t i = 0; i < sibling_folder_names.size(); i++) {
        paired.push_back({sibling_folder_names[i], sibling_folder_paths[i]});
    }
    std::sort(paired.begin(), paired.end());

    sibling_folder_names.clear();
    sibling_folder_paths.clear();
    for (const auto& p : paired) {
        sibling_folder_names.push_back(p.first);
        sibling_folder_paths.push_back(p.second);
    }

    move_game_dialog_active = true;
}

void execute_move_game() {
    if (move_target_game_idx < 0 || move_target_game_idx >= (int)new_game_files.size()) {
        move_game_dialog_active = false;
        return;
    }
    if (selected_folder_idx < 0 || selected_folder_idx >= (int)sibling_folder_paths.size()) {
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

    std::string target_dir = sibling_folder_paths[selected_folder_idx];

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

    // Check if this game is currently running in any session
    for (int i = 0; i < (int)c_sessionNames.size(); i++) {
        if (c_sessionNames[i] == game_name) {
            sendCommandToJava(0x0E, i); // CMD_CLOSE_GAME_SESSION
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

    draw_string(renderer, "CHUYỂN GAME SANG THƯ MỤC KHÁC", 90, 95, 1, gold);

    std::string name_disp = "Game: " + move_target_game_name;
    if (name_disp.length() > 42) name_disp = name_disp.substr(0, 39) + "...";
    draw_string(renderer, name_disp, 90, 115, 1, cyan);

    SDL_SetRenderDrawColor(renderer, 60, 80, 110, 255);
    SDL_RenderDrawLine(renderer, 90, 133, 550, 133);

    SDL_Rect list_area = { 90, 140, 460, 210 };
    SDL_SetRenderDrawColor(renderer, 18, 24, 36, 255);
    SDL_RenderFillRect(renderer, &list_area);
    SDL_SetRenderDrawColor(renderer, 45, 60, 85, 255);
    SDL_RenderDrawRect(renderer, &list_area);

    if (sibling_folder_names.empty()) {
        draw_string_centered(renderer, "Không tìm thấy thư mục cùng cấp!", 320, 230, 1, gray);
    } else {
        int item_height = 36;
        int max_items = 5;
        int scroll_offset = 0;
        if (selected_folder_idx >= max_items) {
            scroll_offset = selected_folder_idx - max_items + 1;
        }

        SDL_RenderSetClipRect(renderer, &list_area);

        for (int i = scroll_offset; i < std::min((int)sibling_folder_names.size(), scroll_offset + max_items); i++) {
            int item_y = 145 + (i - scroll_offset) * item_height;
            SDL_Rect item_rect = { 95, item_y, 450, item_height - 4 };

            bool is_sel = (i == selected_folder_idx);
            if (is_sel) {
                SDL_SetRenderDrawColor(renderer, 35, 100, 160, 255);
                SDL_RenderFillRect(renderer, &item_rect);
                SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
                SDL_RenderDrawRect(renderer, &item_rect);
                SDL_Rect inner_sel = { 96, item_y + 1, 448, item_height - 6 };
                SDL_RenderDrawRect(renderer, &inner_sel);
            } else {
                SDL_SetRenderDrawColor(renderer, 28, 36, 52, 255);
                SDL_RenderFillRect(renderer, &item_rect);
                SDL_SetRenderDrawColor(renderer, 50, 65, 90, 255);
                SDL_RenderDrawRect(renderer, &item_rect);
            }

            std::string folder_disp = "[DIR] " + sibling_folder_names[i];
            if (folder_disp.length() > 40) folder_disp = folder_disp.substr(0, 37) + "...";
            draw_string(renderer, folder_disp, 110, item_y + 8, 1, is_sel ? gold : white);
        }

        SDL_RenderSetClipRect(renderer, NULL);
    }

    draw_string(renderer, "Lên/Xuống: Chọn | A: Chuyển | B/Select: Hủy", 90, 365, 1, gray);
}

void draw_confirm_dialog(SDL_Renderer* renderer) {
    if (confirm_dialog_type == CONFIRM_NONE) return;

    // Semi-transparent overlay over current menu
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 190);
    SDL_RenderFillRect(renderer, NULL);

    // Confirmation box (width 480, height 170, centered: x=80, y=155)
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

    // --- LEFT SIDE: Text Information (x = 100..400) ---
    std::string title = "";
    if (confirm_dialog_type == CONFIRM_CLOSE_GAME) {
        title = "ĐÓNG GAME ĐANG CHẠY?";
        draw_string(renderer, title, 100, 170, 1, gold);
    } else if (confirm_dialog_type == CONFIRM_DELETE_GAME) {
        title = "XÓA GAME KHỎI MENU?";
        draw_string(renderer, title, 100, 170, 1, red);
    }

    // Target game name (display up to 2 lines if long)
    std::string name_disp = confirm_target_name;
    if (name_disp.length() <= 35) {
        draw_string(renderer, name_disp, 100, 202, 1, cyan);
    } else {
        std::string line1 = name_disp.substr(0, 35);
        std::string line2 = name_disp.length() > 70 ? (name_disp.substr(35, 32) + "...") : name_disp.substr(35);
        draw_string(renderer, line1, 100, 198, 1, cyan);
        draw_string(renderer, line2, 100, 216, 1, cyan);
    }

    // Hint instruction at bottom left
    draw_string(renderer, "Lên/Xuống: Chọn  A: Chọn  B: Hủy", 100, 295, 1, SDL_Color{160, 160, 160, 255});

    // --- RIGHT SIDE: Stacked Buttons at 60% size (x = 425..545, width = 120, height = 36) ---
    // Top button: Confirm (Xác nhận), Bottom button: Cancel (Hủy)
    SDL_Rect btn_ok = { 425, 172, 120, 36 };
    SDL_Rect btn_cancel = { 425, 222, 120, 36 };

    // 1. Draw OK / Confirm button (Top)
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

    // 2. Draw Cancel button (Bottom)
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
    // 1. Semi-transparent overlay
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 20, 24, 35, 200);
    SDL_RenderFillRect(renderer, NULL);

    // 2. Menu background box (640x480 screen assumed, center box 580x430 with reduced padding)
    SDL_Rect menu_box = { 30, 25, 580, 430 };
    SDL_SetRenderDrawColor(renderer, 35, 45, 65, 255);
    SDL_RenderFillRect(renderer, &menu_box);
    SDL_SetRenderDrawColor(renderer, 60, 80, 110, 255);
    SDL_RenderDrawRect(renderer, &menu_box);

    // Colors
    SDL_Color gold = { 255, 215, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 0, 220, 255, 255 };
    SDL_Color gray = { 180, 180, 180, 255 };

    // Header
    draw_string_centered(renderer, "CẤU HÌNH HỆ THỐNG", 320, 38, 2, gold);

    // Game Selector Row (on top, index 0)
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

    // Viewport clip for horizontal icon scrolling
    SDL_Rect clip_rect = { 45, 68, 550, 84 };
    SDL_RenderSetClipRect(renderer, &clip_rect);

    int icon_size = 64;
    int icon_spacing = 80;
    int center_x = 320;
    int start_x = center_x - (c_switcherIndex * icon_spacing) - icon_size / 2;
    int icon_y = 78;

    for (int i = 0; i <= c_sessionCount; i++) {
        int x = start_x + i * icon_spacing;
        
        // Draw selected highlight border around the icon
        if (i == c_switcherIndex) {
            SDL_Rect icon_border = { x - 4, icon_y - 4, icon_size + 8, icon_size + 8 };
            if (c_menuSelectedIndex == 0) {
                SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255); // Gold
            } else {
                SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255); // Cyan
            }
            SDL_RenderDrawRect(renderer, &icon_border);
            SDL_Rect inner_border = { x - 3, icon_y - 3, icon_size + 6, icon_size + 6 };
            SDL_RenderDrawRect(renderer, &inner_border);
        }

        if (i == 0) {
            // Draw a placeholder box with a "+" symbol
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
    SDL_RenderSetClipRect(renderer, NULL); // reset clip

    // Display the currently selected game name below the icons row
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

    // Prepare settings values
    std::string rotation_str = std::to_string(c_rotation * 90) + " độ";
    char speed_buf[32];
    if (c_speedMultiplier == (int)c_speedMultiplier) {
        sprintf(speed_buf, "x%d", (int)c_speedMultiplier);
    } else {
        sprintf(speed_buf, "x%.1f", c_speedMultiplier);
    }
    std::string speed_str = speed_buf;
    std::string quality_str = (c_scaleQuality == 1) ? "Bật" : "Tắt";
    std::string showkey_str = c_showKey ? "Bật" : "Tắt";
    std::string showfps_str = (c_showFpsPosition > 0) ? ("Vị trí " + std::to_string(c_showFpsPosition)) : "Tắt";
    std::string runinbg_str = c_runInBackground ? "Bật" : "Tắt";

    struct MenuItem {
        std::string label;
        std::string value;
    };

    MenuItem items[] = {
        { "", "" }, // 0: Game Switcher (drawn above)
        { "Xoay màn hình", rotation_str },
        { "Tốc độ game", speed_str },
        { "Mượt hình ảnh", quality_str },
        { "Hiển thị mã phím", showkey_str },
        { "Hiển thị FPS", showfps_str },
        { "Chạy ẩn dưới nền", runinbg_str },
        { "Thiết lập bàn phím", "[Nhấn Start]" }
    };

    // Draw remaining setting rows (indices 1 to 7)
    int start_y = 180;
    int row_height = 30;
    for (int i = 1; i < 8; i++) {
        int y = start_y + (i - 1) * row_height;
        if (i == c_menuSelectedIndex) {
            SDL_Rect select_rect = { 40, y - 5, 560, row_height };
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

    // Footer
    if (c_menuSelectedIndex == 0 && c_switcherIndex > 0) {
        draw_string_centered(renderer, "Select/B: Tắt | X: Đóng game | Start: Xong", 320, 425, 1, gray);
    } else {
        draw_string_centered(renderer, "Select/B: Tắt | Start: Xong", 320, 425, 1, gray);
    }

    // Draw confirmation dialog overlay if active
    draw_confirm_dialog(renderer);
}

void draw_new_game_menu_ui(SDL_Renderer* renderer) {
    // 1. Semi-transparent overlay
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 20, 24, 35, 200);
    SDL_RenderFillRect(renderer, NULL);

    // 2. Menu background box (640x480 screen assumed, center box 580x430 with reduced padding)
    SDL_Rect menu_box = { 30, 25, 580, 430 };
    SDL_SetRenderDrawColor(renderer, 35, 45, 65, 255);
    SDL_RenderFillRect(renderer, &menu_box);
    SDL_SetRenderDrawColor(renderer, 60, 80, 110, 255);
    SDL_RenderDrawRect(renderer, &menu_box);

    SDL_Color gold = { 255, 215, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 0, 220, 255, 255 };
    SDL_Color gray = { 180, 180, 180, 255 };

    // Title
	std::string dir_name = c_rootPath.substr(c_rootPath.substr(0, c_rootPath.length() - 1).find_last_of('/'));
    draw_string(renderer, "CHẠY GAME MỚI: "+dir_name, 40, 40, 2, gold);
    draw_string(renderer, "D-Pad: Chọn | A: Chạy | X: Xóa | Y: Chuyển | Select/B: Trở lại", 80, 65, 1, gray);

    // Viewport clip for vertical grid scrolling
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
                    printf("[scan_new_games] Loading BMP: %s -> %s\n", bmp_path.c_str(), bmp ? "SUCCESS" : "FAILED");
                    fflush(stdout);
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
                                printf("[scan_new_games] Loading BMP: %s -> SUCCESS\n", bmp_path.c_str());
                                fflush(stdout);
                                SDL_SetColorKey(bmp, SDL_TRUE, SDL_MapRGB(bmp->format, 255, 0, 255));
                                new_game_textures[i] = SDL_CreateTextureFromSurface(renderer, bmp);
                                SDL_FreeSurface(bmp);
                            }
                        }
                    }
                }
            }
        }

        // Draw highlight border if selected
        if (i == selected_new_game_idx) {
            SDL_Rect icon_border = { x - 4, y - 4, icon_size + 8, icon_size + 8 };
            SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255); // Gold
            SDL_RenderDrawRect(renderer, &icon_border);
            SDL_Rect inner_border = { x - 3, y - 3, icon_size + 6, icon_size + 6 };
            SDL_RenderDrawRect(renderer, &inner_border);
        }

        // Draw Icon or placeholder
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

        // Draw Play Icon Overlay if game is already running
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
            
            // Draw semi-transparent black background box in the top-left
            SDL_Rect play_bg = { box_x, box_y, box_size, box_size };
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 180);
            SDL_RenderFillRect(renderer, &play_bg);
            
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 180);
            SDL_RenderDrawRect(renderer, &play_bg);
            
            // Center of the play symbol within the box
            int cx = box_x + box_size / 2;
            int cy = box_y + box_size / 2;
            
            // Draw play triangle pointing right
            SDL_SetRenderDrawColor(renderer, 0, 255, 128, 255); // Neon Green/Cyan
            for (int px = cx - 3; px <= cx + 4; px++) {
                float t = (px - (cx - 3)) / 7.0f;
                int half_h = (int)(4.0f * (1.0f - t));
                SDL_RenderDrawLine(renderer, px, cy - half_h, px, cy + half_h);
            }
        }
    }
    SDL_RenderSetClipRect(renderer, NULL); // reset clip

    // Display selected game name at the bottom of the sub-menu box
    if (selected_new_game_idx >= 0 && selected_new_game_idx < (int)new_game_names.size()) {
        std::string sel_game_name = new_game_names[selected_new_game_idx];
        draw_string_centered(renderer, sel_game_name, 320, 405, 1, cyan);
    }

    // Draw confirmation dialog overlay if active
    draw_confirm_dialog(renderer);
    draw_move_game_dialog(renderer);
}

void drawFrame(unsigned char *frame, SDL_Texture *mTexture,size_t pitch, SDL_Rect *dest, int interFrame = 16)
{
	//Cutoff rendering at 60fps，毫秒
	//if (SDL_GetTicks() - last_time < interFrame) {
	//	return;
	//}

	last_time = SDL_GetTicks();

	SDL_RenderClear(mRenderer);
	//SDL_RenderCopy(mRenderer, mBackground, NULL, NULL);
	
	SDL_UpdateTexture(mTexture, NULL, frame, pitch);
	SDL_RenderCopy(mRenderer, mTexture, NULL, dest);
	
	/* if(rotate)
		SDL_RenderCopy(mRenderer, romOverlay, NULL, dest);
	else
		SDL_RenderCopy(mRenderer, mOverlay, NULL, dest); */

	if (vk_active) {
		int vx = dest ? dest->x : 0;
		int vy = dest ? dest->y : 0;
		int vw = (dest && dest->w > 0) ? dest->w : display_width;
		int vh = (dest && dest->h > 0) ? dest->h : display_height;
		if (vw <= 0) vw = 640;
		if (vh <= 0) vh = 480;
		draw_keyboard(mRenderer, vx, vy, vw, vh);
	}

	//更新到屏幕
	SDL_RenderPresent(mRenderer);
	
}

/******************************************************** Processing Function */
void init(int scale_quality = 0)
{
	// Reset keyboard state & signal file on startup
	vk_active = false;
	FILE* fk = fopen("/tmp/freej2me_kb", "w");
	if (fk) {
		fprintf(fk, "0");
		fclose(fk);
	}

	if (source_width == 0 || source_height == 0)
	{
		std::cout << "anbu: Neither width nor height parameters can be 0." << std::endl;
		exit(0);
	}
	//if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0 )
	if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) 
	{
		std::cout<<"SDL无法初始化! SDL_Error: "<<SDL_GetError()<<std::endl;
		exit(0);
	}
	
	if (SDL_NumJoysticks() >= 1)
	{
		std::cout<<"NumJoysticks "<< SDL_NumJoysticks()<<std::endl;
		
		SDL_JoystickEventState(SDL_ENABLE);
		
		g_joystick = SDL_JoystickOpen(0);
		if (g_joystick == NULL)
		{
			std::cout<<"Unable to open joystick."<<std::endl;
			exit(0);
		}
	}
	
	printf("轴数量:%d 按钮数量:%d 轨迹球数量:%d hat数量:%d\n",SDL_JoystickNumAxes(g_joystick),SDL_JoystickNumButtons(g_joystick),SDL_JoystickNumBalls(g_joystick),SDL_JoystickNumHats(g_joystick));

	printf("scale_quality=%d\n", scale_quality);
	printf("scale_quality=%d\n", scale_quality);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, scale_quality == 1 ? "best" : "0");

	int window_flag = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
	
	int window_x = SDL_WINDOWPOS_UNDEFINED, window_y = SDL_WINDOWPOS_UNDEFINED;

	try{
		mWindow = SDL_CreateWindow(NULL, window_x, window_y, display_width, display_height, window_flag);
		
	}
	catch(std::exception& e)
	{
		std::cout << "SDL_CreateWindow err:"<<e.what() << std::endl;
		exit(-1);
	}
	
	if(mWindow == NULL) {
        std::cout<<"Could not create window: "<<SDL_GetError()<<std::endl;
        exit(-1);
    }
	

	Uint32 render_flag = SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC;

    mRenderer = SDL_CreateRenderer(mWindow, -1, render_flag);
	
    SDL_RenderSetLogicalSize(mRenderer, display_width, display_height);
    SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255);
	
	SDL_RenderClear(mRenderer);
	SDL_RenderPresent(mRenderer);
	
}

void loadBackground()
{	
	SDL_Surface *bmp = NULL;
	bmp = SDL_LoadBMP("bg.bmp");
    if (bmp == NULL) {
        std::cout<<"SDL_LoadBMP failed: "<<SDL_GetError()<<std::endl;
    }
	

    mBackground = SDL_CreateTextureFromSurface(mRenderer, bmp);
	
    SDL_FreeSurface(bmp);
}

void loadOverlay(SDL_Rect &rect)
{
	int psize =  overlay_scale * rect.w / source_width;
	int size = rect.w * rect.h * 4;
	unsigned char *bytes = new unsigned char[size];

	for (int h = 0; h < rect.h; h++)
		for (int w = 0; w < rect.w; w++)
		{
			int c = (h * rect.w + w) * 4;
			bytes[c] = 64;
			bytes[c+1] = 64;
			bytes[c+2] = 64;
			bytes[c+3] = w % psize == 0 || h % psize == 0 ? 32 : 0;
		}

	mOverlay = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, rect.w, rect.h);
	romOverlay = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, rect.h, rect.w);
	
	SDL_SetTextureBlendMode(mOverlay, SDL_BLENDMODE_BLEND);
	SDL_UpdateTexture(mOverlay, NULL, bytes, rect.w * sizeof(unsigned char) * 4);
	
	SDL_SetTextureBlendMode(romOverlay, SDL_BLENDMODE_BLEND);
	SDL_UpdateTexture(romOverlay, NULL, bytes, rect.h * sizeof(unsigned char) * 4);
	
	delete[] bytes;
}


void startStreaming()
{
	size_t pitch;
	SDL_Rect dest;
	
	dest= getDestinationRect(source_width,source_height);
	pitch= source_width * sizeof(char) * BYTES;
	//纹理大小是jar游戏大小
	mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
	
	//loadBackground();
	//loadOverlay(dest);
	
	size_t num_chars = source_width * source_height * BYTES;
	unsigned char* frame = new unsigned char[num_chars];
	
	//从输入流里读取到frame
	while (capturing)
	{
		vk_poll_state();

		// Process deferred menu request flags in main thread (EGL context safe)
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
			free_new_game_textures();
			new_game_menu_active = false;
			move_game_dialog_active = false;
			request_back_to_main_menu = false;
		}

		// Check hotkey hold duration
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
			SDL_Delay(16); // ~60fps
			continue;
		}

		int frame_state = updateFrameTimeout(num_chars, frame, 16);
		if (frame_state == 0) { // Timeout
			if (vk_active) {
				// Re-render last frame + virtual keyboard so cursor movements update smoothly
				drawFrame(frame, mTexture, pitch, &dest);
			}
			continue;
		}
		if (frame_state == -1) { // EOF or error
			if (!sendQuitEvent()) {
				break;
			}
		}
		
		if(use_mouse)
		{
			int t=0;
			for(int i=0; i<22; i++)
			{
				for (int j=0; j<17; j++)
				{
					if((joymouseX+j>=source_width) || (joymouseY+i>=source_height))
					{
						continue;
					}
					t = ((joymouseY + i)*source_width+(joymouseX + j))*BYTES;
					
					switch (joymouseImage[(i*17)+j])
					{
						case 1: 
							frame[t] = 0x00; 
							frame[t+1] = 0x00;
							break;
						case 2: 
							frame[t] = 0xFF; 
							frame[t+1] = 0xFF; 
							break;
					}
					
				}
			}
		}
		
		drawFrame(frame, mTexture,pitch, &dest);
		
	}

	if(g_joystick)
	{
		SDL_JoystickClose(g_joystick);
	}
	SDL_DestroyTexture(mTexture);
	//SDL_DestroyTexture(mBackground);
	
	// SDL_DestroyTexture(mOverlay);
	// SDL_DestroyTexture(romOverlay);
	
	SDL_DestroyRenderer(mRenderer);
	
    SDL_DestroyWindow(mWindow);
	delete[] frame;
}

void updateMouse(int direct)
{
	switch(direct)
	{
		case SDLK_UP:
			if(joymouseY<6)
			{
				joymouseY=0;
			}
			else
			{
				joymouseY-=6;
			}
			break;
		case SDLK_DOWN:
			if(joymouseY+6>=source_height-11)
			{
				joymouseY=source_height-11;
			}
			else
			{
				joymouseY+=6;
			}
			break;
		case SDLK_LEFT:
			if(joymouseX<6)
			{
				joymouseX=0;
			}
			else
			{
				joymouseX-=6;
			}
			break;
		case SDLK_RIGHT:
			if(joymouseX+6>=source_width-8)
			{
				joymouseX=source_width-8;
			}
			else
			{
				joymouseX+=6;
			}
			break;
		
	}
}

void *startCapturing(void *args)
{
	int mod=0;
	int ignore=0;
	int key=0;
	//int isFirst=1;
	while (capturing)
	{
		SDL_Event event;
		//if (SDL_WaitEvent(&event))
		while(SDL_PollEvent(&event))
		{
			switch (event.type)
			{
				case SDL_QUIT:
					capturing = false;
					sendKey(-1, true);
					fflush(stderr);
					//continue;
					break;
				/* case SDL_KEYDOWN:
				case SDL_KEYUP:
					std::cout << "key:"<<SDL_GetKeyName(event.key.keysym.sym) << " keycode:"<< event.key.keysym.sym<< " press:"<<event.key.state << std::endl;
					fflush(stdout);
					break; */
				case SDL_JOYHATMOTION:
					/* printf("jhat.hat:%x jhat.value:%x event.key.state:%d \n",event.jhat.hat, event.jhat.value, event.key.state);
					fflush(stdout); */
					if ( event.jhat.value == SDL_HAT_UP )
					{
						event.type=SDL_JOYBUTTONDOWN;
						event.jbutton.button=M_UP;
						event.jbutton.state = SDL_PRESSED;
						
					}
					
					else if ( event.jhat.value == SDL_HAT_DOWN )
					{
						
						event.type=SDL_JOYBUTTONDOWN;
						event.jbutton.button=M_DOWN;
						event.jbutton.state = SDL_PRESSED;
					}
					
					else if ( event.jhat.value == SDL_HAT_LEFT )
					{
						
						event.type=SDL_JOYBUTTONDOWN;
						event.jbutton.button=M_LEFT;
						event.jbutton.state = SDL_PRESSED;
					}
					
					else if ( event.jhat.value == SDL_HAT_RIGHT )
					{
						
						event.type=SDL_JOYBUTTONDOWN;
						event.jbutton.button=M_RIGHT;
						event.jbutton.state = SDL_PRESSED;
					}
					
					//else if( event.jhat.value == 0 )
					else
					{
						event.type=SDL_JOYBUTTONUP;
						event.jbutton.button=j_btn;
						event.jbutton.state = SDL_RELEASED;
						
						
						joyButtons[M_UP].isPressed=false;
						joyButtons[M_DOWN].isPressed=false;
						joyButtons[M_LEFT].isPressed=false;
						joyButtons[M_RIGHT].isPressed=false;
						
					}

					// if ( event.jhat.value | SDL_HAT_RIGHTDOWN )
					// {
						
					// }
					//break;

				case SDL_JOYBUTTONDOWN:
				case SDL_JOYBUTTONUP:
				{
					/* printf("btn:%x %x %d\n",event.jbutton.button,event.key.keysym.sym, event.type);
					fflush(stdout); */
				
					if(event.jbutton.button>=M_UP && event.jbutton.button<=M_RIGHT)
					{
						j_btn=event.jbutton.button;
						joyButtons[j_btn].isPressed = (event.jbutton.state == SDL_PRESSED); 
						//joyButtons[j_btn].m_timer = 0;
					}
				
					key = event.jbutton.button;
					// log key
					//printf("[sdl] key: %d %d\n", key, event.type);
					//fflush(stdout);
					// --- Intercept/Handle SELECT (Hotkey) and Menu Mode (Joystick) ---
					if (key != M_select && event.type == SDL_JOYBUTTONDOWN) {
						hotkey_pressed = false;
					}

					if (key == M_select) {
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
								break; // Ignore duplicate / rapid repeat input event (< 130ms)
							}
							last_menu_input_time = now_ticks;

							if (confirm_dialog_type != CONFIRM_NONE) {
								if (key == M_UP || key == M_LEFT) {
									confirm_selected_option = 1; // Top button (Xác nhận)
								} else if (key == M_DOWN || key == M_RIGHT) {
									confirm_selected_option = 0; // Bottom button (Hủy)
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
									selected_folder_idx = std::min((int)sibling_folder_names.size() - 1, selected_folder_idx + 1);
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
									c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 8) % 8;
								} else if (key == M_DOWN) {
									c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 8;
								} else if (key == M_LEFT) {
									handle_menu_change(false);
								} else if (key == M_RIGHT) {
									handle_menu_change(true);
								} else if (key == M_start) {
									if (c_menuSelectedIndex == 7) {
										request_apply_menu = true;
										sendCommandToJava(0x0A, 0); // CMD_KEY_CONFIG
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
									} else if (c_menuSelectedIndex == 7) {
										request_apply_menu = true;
										sendCommandToJava(0x0A, 0); // CMD_KEY_CONFIG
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
						break; // Intercept: don't send to Java
					}

					// --- Virtual Keyboard Input Interception ---
					if (vk_active) {
						if (event.type == SDL_JOYBUTTONDOWN) {
							if (key == M_X) { // Physical X button toggles Shift mode (abc -> ABC -> #+=)
								vk_mode = (vk_mode + 1) % 3;
								break;
							}
							if (key == KEY_0 || key == M_B) { // B button -> Backspace
								sendKbAction(0); // DEL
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
								break; // Intercept key
							}
						} else if (event.type == SDL_JOYBUTTONUP) {
							if (key == M_UP || key == M_DOWN || key == M_LEFT || key == M_RIGHT 
								|| key == KEY_OK || key == M_A || key == M_X || key == KEY_0 || key == M_B) {
								break; // Intercept release event
							}
						}
					}

					if (key == M_QUIT2) {
						capturing = false;
						sendKey(-1, true);
						fflush(stderr);
						//continue;
						break;
					}
					
					else if(key==KEY_RIGHT)//A=右键
					{
						key=SDLK_w;
					}
					else if(key==KEY_0)//B=0
					{
						if(!ignore)
						{
							key=SDLK_0;
						}
						else
						{
							key=SDLK_x;//英文x，这里只要不冲突就行
							ignore=0;
						}
						
						
						if(mod && event.type == SDL_JOYBUTTONDOWN)
						{
							key=SDLK_x;//英文x，这里只要不冲突就行
							mod=0;
							rotate=(1+rotate)%3;//连续旋转
							ignore=1;//忽略下次0键的释放
						}
						
					}
					else if(key==KEY_OK) //X=ok
					{
						key=SDLK_RETURN;
						
						if(use_mouse)
						{
							sendKey(key, event.jbutton.state == SDL_PRESSED);
							fflush(stderr);
							//continue;
							break;
						}
						
					}
					else if(key==KEY_LEFT) //Y=左键
					{
						
						if(!ignore)
						{
							key=SDLK_q;
						}
						else
						{
							key=SDLK_x;//英文x，这里只要不冲突就行
							ignore=0;
						}
						
						
						if(mod && event.type == SDL_JOYBUTTONDOWN)
						{
							key=SDLK_x;//英文x，这里只要不冲突就行
							mod=0;
							use_mouse=1-use_mouse;//切换鼠标
							ignore=1;//忽略下次y键的释放
						}
						
						
					}
					else if(key==M_UP)//上
					{
						key=SDLK_UP;
						if(rotate==1)
						{
							key=SDLK_RIGHT;
						}
						else if(rotate==2)
						{
							key=SDLK_LEFT;
						}
						
						if(use_mouse && event.jbutton.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
						
					}
					else if(key==M_DOWN)//下
					{
						key=SDLK_DOWN;
						if(rotate==1)
						{
							key=SDLK_LEFT;
						}
						else if(rotate==2)
						{
							key=SDLK_RIGHT;
						}
						
						if(use_mouse && event.jbutton.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
					}
					else if(key==M_LEFT) //左
					{
						key=SDLK_LEFT;
						if(rotate==1)
						{
							key=SDLK_UP;
						}
						else if(rotate==2)
						{
							key=SDLK_DOWN;
						}
						
						if(use_mouse && event.jbutton.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
					}
					else if(key==M_RIGHT) //右
					{
						key=SDLK_RIGHT;
						if(rotate==1)
						{
							key=SDLK_DOWN;
						}
						else if(rotate==2)
						{
							key=SDLK_UP;
						}
						
						if(use_mouse && event.jbutton.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
					}
					else if(key==KEY_POUND) //start=#
					{
						if(!ignore)
						{
							key=SDLK_r;
						}
						else
						{
							key=SDLK_x;//英文x，这里只要不冲突就行
							ignore=0;
						}
						
						
						
						if(mod && event.type == SDL_JOYBUTTONDOWN)
						{
							key=SDLK_c;//英文c,发送到java,作为切换按键模式的信号
							mod=0;
							ignore=1;
						}
						
					}
					else if(key==KEY_STAR) //select=*
					{
						key=SDLK_e;
					}
					else if(key==KEY_1) //L1=1
					{
						key=SDLK_1;
					}
					else if(key==KEY_7) //L2=7
					{
						key=SDLK_7;
					}
					else if(key==KEY_3) //R1=3
					{
						key=SDLK_3;
					}
					else if(key==KEY_9) //R2=9
					{
						key=SDLK_9;
					}
					else if(key==M_VolP) //vol+
					{
						key=SDLK_u;
					}
					else if(key==M_VolS) //vol-
					{
						key=SDLK_d;
					}
					
					
					//按住select键
					if(event.type == SDL_JOYBUTTONDOWN && event.jbutton.button == M_select){mod=1;}
					else if(event.type == SDL_JOYBUTTONUP && event.jbutton.button == M_select){mod=0;}
					
					if(!use_mouse)
					{
						sendKey(key, event.jbutton.state == SDL_PRESSED);
					}
				}
				break;
				
				case SDL_JOYAXISMOTION:
				{
					if (vk_active) {
						break; // Intercept axis motion when virtual keyboard is active
					}
					int cmdId = 0x20 + event.jaxis.axis;
					sendCommandToJava(cmdId, event.jaxis.value);

					#define AXIS_THRESHOLD 20000
					if (event.jaxis.axis == 0) // Cần trái - Trục X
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
					else if (event.jaxis.axis == 1) // Cần trái - Trục Y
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
					else if (event.jaxis.axis == 2) // Cần phải - Trục X
					{
						if (event.jaxis.value < -AXIS_THRESHOLD)
						{
							if (!state_rjoy_left) { state_rjoy_left = true; sendKey(VKEY_RJOY_LEFT, true); }
						}
						else if (event.jaxis.value > AXIS_THRESHOLD)
						{
							if (!state_rjoy_right) { state_rjoy_right = true; sendKey(VKEY_RJOY_RIGHT, true); }
						}
						else
						{
							if (state_rjoy_left) { state_rjoy_left = false; sendKey(VKEY_RJOY_LEFT, false); }
							if (state_rjoy_right) { state_rjoy_right = false; sendKey(VKEY_RJOY_RIGHT, false); }
						}
					}
					else if (event.jaxis.axis == 3) // Cần phải - Trục Y
					{
						if (event.jaxis.value < -AXIS_THRESHOLD)
						{
							if (!state_rjoy_up) { state_rjoy_up = true; sendKey(VKEY_RJOY_UP, true); }
						}
						else if (event.jaxis.value > AXIS_THRESHOLD)
						{
							if (!state_rjoy_down) { state_rjoy_down = true; sendKey(VKEY_RJOY_DOWN, true); }
						}
						else
						{
							if (state_rjoy_up) { state_rjoy_up = false; sendKey(VKEY_RJOY_UP, false); }
							if (state_rjoy_down) { state_rjoy_down = false; sendKey(VKEY_RJOY_DOWN, false); }
						}
					}
				}
				break;
				
				case SDL_KEYDOWN:
				case SDL_KEYUP:
				{
					int key = event.key.keysym.sym;

					// --- Intercept/Handle SELECT/TAB (Hotkey) and Menu Mode (Keyboard) ---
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
									// Tap: forward key to Java
									sendKey(key, true);
									sendKey(key, false);
									fflush(stderr);
								}
							}
						}
						break; // Intercept
					}

					if (menu_active) {
						if (event.type == SDL_KEYDOWN) {
							if (move_game_dialog_active) {
								if (key == SDLK_UP) {
									selected_folder_idx = std::max(0, selected_folder_idx - 1);
								} else if (key == SDLK_DOWN) {
									selected_folder_idx = std::min((int)sibling_folder_names.size() - 1, selected_folder_idx + 1);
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
										sendCommandToJava(0x0A, 0); // CMD_KEY_CONFIG
									} else {
										request_apply_menu = true;
									}
								} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) {
									request_cancel_menu = true;
								}
							}
						}
						break; // Intercept: don't send to Java
					}

					if(key==SDLK_UP)//上
					{
						if(rotate==1)
						{
							key=SDLK_RIGHT;
						}
						else if(rotate==2)
						{
							key=SDLK_LEFT;
						}
						
						if(use_mouse && event.key.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
						
					}
					else if(key==SDLK_DOWN)//下
					{
						if(rotate==1)
						{
							key=SDLK_LEFT;
						}
						else if(rotate==2)
						{
							key=SDLK_RIGHT;
						}
						if(use_mouse && event.key.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
					}
					else if(key==SDLK_LEFT) //左
					{
						if(rotate==1)
						{
							key=SDLK_UP;
						}
						else if(rotate==2)
						{
							key=SDLK_DOWN;
						}
						if(use_mouse && event.key.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
					}
					else if(key==SDLK_RIGHT) //右
					{
						if(rotate==1)
						{
							key=SDLK_DOWN;
						}
						else if(rotate==2)
						{
							key=SDLK_UP;
						}
						if(use_mouse && event.key.state == SDL_PRESSED)
						{
							updateMouse(key);
						}
					}
					
					if(!use_mouse)
					{
						sendKey(key, event.key.state == SDL_PRESSED);
					}
				}
				break;
				/* default:
					std::cout<<"未识别的 key type "<<event.type<<std::endl;
					fflush(stdout);
					break; */
					
			}//switch
			fflush(stderr);
		}//while
		
		if(!capturing)
		{
			break;
		}
		
		tick();
		
		LimitFrameRate();
		
	}//while
	fflush(stderr);
	pthread_exit(NULL);
}

int keyname2keycode(const char * name)
{
	if(strcmp(name,"X")==0)
	{
		return M_X;
	}
	else if(strcmp(name,"B")==0)
	{
		return M_B;
	}
	else if(strcmp(name,"A")==0)
	{
		return M_A;
	}
	else if(strcmp(name,"SELECT")==0)
	{
		return M_select;
	}
	else if(strcmp(name,"START")==0)
	{
		return M_start;
	}
	else if(strcmp(name,"Y")==0)
	{
		return M_Y;
	}
	else if(strcmp(name,"L")==0)
	{
		return M_L;
	}
	else if(strcmp(name,"R")==0)
	{
		return M_R;
	}
	else if(strcmp(name,"L2")==0)
	{
		return M_L2;
	}
	else if(strcmp(name,"R2")==0)
	{
		return M_R2;
	}
	
	return 0;
	
}

void defaultKeymap()
{
	KEY_LEFT=M_Y;
	KEY_RIGHT=M_A;
	KEY_OK=M_X;
	KEY_STAR=M_select;
	KEY_POUND=M_start;
	KEY_1=M_L;
	KEY_3=M_R;
	KEY_7=M_L2;
	KEY_9=M_R2;
	KEY_0=M_B;
}

int loadConfig() {
    // 打开文件
    FILE *file = fopen("keymap.cfg", "r");
    if (file == NULL) {
		std::cout  << "打开keymap配置文件失败" << std::endl;
        return -1;
    }
 
    // 确定文件长度
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
 
    // 读取文件内容到字符串
	char *data = (char*)malloc(length + 1);
	size_t read_count = fread(data, 1, length, file);
	fclose(file);
	if (read_count != (size_t)length) {
		std::cout << "读取keymap配置文件失败" << std::endl;
		free(data);
		return -1;
	}
	data[length] = '\0';
    // 解析JSON字符串
    cJSON *json = cJSON_Parse(data);
    if (json == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            std::cout  << "解析json错误:" << error_ptr << std::endl;
        }
        cJSON_Delete(json);
        free(data);
        return -1;
    }
	
	try{
		// 使用cJSON对象
		cJSON *name = cJSON_GetObjectItem(json, "左键");
		KEY_LEFT=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "右键");
		KEY_RIGHT=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "OK");
		KEY_OK=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "*");
		KEY_STAR=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "#");
		KEY_POUND=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "0");
		KEY_0=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "1");
		KEY_1=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "3");
		KEY_3=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "7");
		KEY_7=keyname2keycode(name->valuestring);
		
		name = cJSON_GetObjectItem(json, "9");
		KEY_9=keyname2keycode(name->valuestring);
		
	}
	catch(std::exception& e)
	{
		
		defaultKeymap();
		
		std::cout << "解析json出错:"<<e.what() << std::endl;
		return -1;
	}
 
 
    // 清理工作
    cJSON_Delete(json);
    free(data);
 
    return 0;
}


/*********************************************************************** Main */
int main(int argc, char* argv[])
{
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

		
		display_width = 640;
		display_height = 480;
		
	}
	else{
		exit(0);
	}
	
	loadConfig();
	init(scale_quality);
	
	initButtonStates();
	
	if (pthread_create(&t_capturing, 0, &startCapturing, NULL))
	{
		std::cout << "Unable to start thread, exiting ..." << std::endl;
		SDL_Quit();
		return 1;
	}

	startStreaming();
	pthread_join(t_capturing, NULL);
	SDL_ShowCursor(false);
	SDL_Quit();
	return 0;
}
