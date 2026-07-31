/*
Anbu, an interface between FreeJ2ME emulator and SDL2
Authors:
	Anbu        Saket Dandawate (hex @ retropie)
	FreeJ2ME    D. Richardson (recompile @ retropie)
	
To compile : g++ -std=c++11 -lSDL2 -lpthread -lfreeimage -o anbu anbu.cpp

This file is part of FreeJ2ME.

FreeJ2ME is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

FreeJ2ME is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with FreeJ2ME.  If not, see http://www.gnu.org/licenses/

*/
#include <iostream>
#include <pthread.h>
#include <SDL2/SDL.h>
#include <sys/select.h>
#include "cJSON.h"
#include "font8x8.h"

#define BYTES 2
//miyoo mini
#define M_A SDLK_SPACE
#define M_B SDLK_LCTRL
#define M_X SDLK_LSHIFT
#define M_Y SDLK_LALT
#define M_start SDLK_RETURN
#define M_select SDLK_RCTRL
#define M_L SDLK_e
#define M_L2 SDLK_TAB
#define M_R SDLK_t
#define M_R2 SDLK_BACKSPACE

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

//原始游戏画面大小
int source_width = 0, source_height = 0;
//miyoo的屏幕大小
int display_width = 640, display_height = 480;
//int last_time = 0;

bool capturing = true;
int rotate=0;

SDL_Renderer *mRenderer;
SDL_Texture *mTexture;
SDL_Texture *romTexture;
SDL_Texture *mBackground;
SDL_Window *mWindow;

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


void sendKey(int key, bool pressed)
{
	//std::cerr<<"key name:"<<SDL_GetKeyName(key)<<" key num:"<<key<<" pressed:"<<pressed <<std::endl;
	
	Uint8 bytes [5];
	bytes[0] = (Uint8) ((use_mouse << 4 & 0xF0) | pressed);
	
	if(use_mouse)
	{
		bytes[1] = (Uint8) (joymouseX >> 8 & 0xFF);
		bytes[2] = (Uint8) (joymouseX & 0xFF);
		bytes[3] = (Uint8) (joymouseY >> 8 & 0xFF);
		bytes[4] = (Uint8) (joymouseY & 0xFF);
	}
	else
	{
		bytes[1] = (Uint8) (key >> 24 & 0xFF);
		bytes[2] = (Uint8) (key >> 16 & 0xFF);
		bytes[3] = (Uint8) (key >> 8 & 0xFF);
		bytes[4] = (Uint8) (key & 0xFF);
	}
	
	
	fwrite(&bytes, sizeof(Uint8), 5, stdout);
	fflush(stdout);
}

void sendCommandToJava(unsigned char cmd_id, int value)
{
	unsigned char bytes [5];
	bytes[0] = 0x20; // 0x20 indicates Command Mode
	bytes[1] = cmd_id;
	bytes[2] = (unsigned char) (value >> 16 & 0xFF);
	bytes[3] = (unsigned char) (value >> 8 & 0xFF);
	bytes[4] = (unsigned char) (value & 0xFF);
	
	fwrite(&bytes, sizeof(unsigned char), 5, stdout);
	fflush(stdout);
}

bool sendQuitEvent()
{
	SDL_Event* quit = new SDL_Event();
	quit->type = SDL_QUIT;
	SDL_PushEvent(quit);
	return true;
}

/********************************************************** Utility Functions */
void loadDisplayDimentions()
{
	display_width = 640;
	display_height=480;
}

//实际显示区域
SDL_Rect getDestinationRect(int source_width,int source_height)
{
	double scale = std::min( (double) display_width/source_width, (double) display_height/source_height );
	int w = source_width * scale, h = source_height * scale;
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
			//dest[i*h*3+j*3+2]=src[j*w*3+(w-i)*3+2];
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
			//dest[(w-i-1)*h*3+j*3+2]=src[(h-j-1)*w*3+(w-i)*3+2];
		}
	}
}

// --- Menu State and UI Drawing in C++ ---
bool menu_active = false;
int c_menuSelectedIndex = 0;
int c_rotation = 0;
float c_speedMultiplier = 1.0f;
int c_scaleQuality = 0;
bool c_showKey = false;
int c_showFpsPosition = 0;
bool c_runInBackground = false;
int c_sessionIndex = 0;


// Hotkey holding variables
bool hotkey_pressed = false;
Uint32 hotkey_press_time = 0;
bool hotkey_triggered_menu = false;

void handle_menu_change(bool right) {
    int dir = right ? 1 : -1;
    switch (c_menuSelectedIndex) {
        case 0: // Rotation
            c_rotation = (c_rotation + dir + 4) % 4;
            rotate = c_rotation; // update global rotation flag in C++
            sendCommandToJava(0x03, c_rotation);
            break;
        case 1: // Speed
            c_speedMultiplier += dir * 0.5f;
            if (c_speedMultiplier < 0.5f) c_speedMultiplier = 0.5f;
            if (c_speedMultiplier > 3.0f) c_speedMultiplier = 3.0f;
            sendCommandToJava(0x04, (int)(c_speedMultiplier * 10)); // send speed * 10
            break;
        case 2: // Filter (Scale Quality)
            c_scaleQuality = 1 - c_scaleQuality;
            // Update SDL Render hint in real-time
            SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, c_scaleQuality == 1 ? "linear" : "nearest");
            sendCommandToJava(0x09, c_scaleQuality);
            break;
        case 3: // Show keycode
            c_showKey = !c_showKey;
            sendCommandToJava(0x05, c_showKey ? 1 : 0);
            break;
        case 4: // Show FPS
            c_showFpsPosition = (c_showFpsPosition + dir + 5) % 5;
            sendCommandToJava(0x06, c_showFpsPosition);
            break;
        case 5: // Run in background
            c_runInBackground = !c_runInBackground;
            sendCommandToJava(0x07, c_runInBackground ? 1 : 0);
            break;
        case 6: // Switch session
            c_sessionIndex = (c_sessionIndex + dir + 2) % 2;
            sendCommandToJava(0x08, c_sessionIndex);
            break;
    }
}

void draw_menu_ui(SDL_Renderer* renderer) {
    // 1. Semi-transparent overlay
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 20, 24, 35, 200);
    SDL_RenderFillRect(renderer, NULL);

    // 2. Menu background box (640x480 screen assumed, center box 500x380)
    SDL_Rect menu_box = { 70, 50, 500, 380 };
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
    draw_string(renderer, "CAU HINH HE THONG", 220, 70, 2, gold);
    draw_string(renderer, "Up/Down: Chon | Left/Right: Thay doi", 180, 105, 1, gray);

    // Prepare label values
    std::string rotation_str = std::to_string(c_rotation * 90) + " deg";
    std::string speed_str = "x" + std::to_string(c_speedMultiplier).substr(0, 3);
    std::string quality_str = (c_scaleQuality == 1) ? "Bat" : "Tat";
    std::string showkey_str = c_showKey ? "Bat" : "Tat";
    std::string showfps_str = (c_showFpsPosition > 0) ? ("Vi tri " + std::to_string(c_showFpsPosition)) : "Tat";
    std::string runinbg_str = c_runInBackground ? "Bat" : "Tat";
    std::string session_str = "Game " + std::to_string(c_sessionIndex);

    struct MenuItem {
        std::string label;
        std::string value;
    };

    MenuItem items[] = {
        { "Xoay man hinh", rotation_str },
        { "Toc do game", speed_str },
        { "Muot hinh anh", quality_str },
        { "Hien thi ma phim", showkey_str },
        { "Hien thi FPS", showfps_str },
        { "Chay duoi nen", runinbg_str },
        { "Chuyen game", session_str },
        { "Cau hinh lai phim", "[Nhan Start]" }
    };

    // Draw rows
    int start_y = 130;
    int row_height = 26;
    for (int i = 0; i < 8; i++) {
        int y = start_y + i * row_height;
        if (i == c_menuSelectedIndex) {
            SDL_Rect select_rect = { 80, y - 4, 480, row_height - 2 };
            SDL_SetRenderDrawColor(renderer, 55, 80, 120, 255);
            SDL_RenderFillRect(renderer, &select_rect);
            SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
            SDL_RenderDrawRect(renderer, &select_rect);
            
            draw_string(renderer, items[i].label, 100, y, 1, gold);
            draw_string(renderer, "< " + items[i].value + " >", 360, y, 1, cyan);
        } else {
            draw_string(renderer, items[i].label, 100, y, 1, white);
            draw_string(renderer, items[i].value, 380, y, 1, white);
        }
    }

    // Footer
    draw_string(renderer, "Select: Thoat | Start: Xac nhan", 210, 395, 1, gray);
}

void drawFrame(unsigned char *frame, SDL_Texture *mTexture,size_t pitch, SDL_Rect *dest, int interFrame = 16)
{
	// Cutoff rendering at 60fps，毫秒
	//if (SDL_GetTicks() - last_time < interFrame) {
	//	return;
	//}

	//last_time = SDL_GetTicks();

	SDL_RenderClear(mRenderer);
	SDL_UpdateTexture(mTexture, NULL, frame, pitch);
	//SDL_RenderCopy(mRenderer, mBackground, NULL, NULL);
	SDL_RenderCopy(mRenderer, mTexture, NULL, dest);
	//SDL_RenderCopyEx(mRenderer, mOverlay, NULL, dest, angle, NULL, SDL_FLIP_NONE);
	//更新到屏幕
	SDL_RenderPresent(mRenderer);
	
}


/******************************************************** Processing Function */
void init()
{
	if (source_width == 0 || source_height == 0)
	{
		std::cerr << "anbu: Neither width nor height parameters can be 0." << std::endl;
		exit(1);
	}

	if(SDL_Init(SDL_INIT_VIDEO) < 0) 
	{
		std::cerr << "Unable to initialize SDL" << std::endl;
		std::cerr <<"SDL无法初始化! SDL_Error: "<<SDL_GetError()<<std::endl;
		exit(1);
	}

	loadDisplayDimentions();

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
	

	int window_flag =  SDL_WINDOW_SHOWN;
	
	int window_x = SDL_WINDOWPOS_UNDEFINED, window_y = SDL_WINDOWPOS_UNDEFINED;

	try{
		mWindow = SDL_CreateWindow(NULL, window_x, window_y, display_width, display_height, window_flag);
		
	}
	catch(std::exception& e)
	{
		std::cerr << "SDL_CreateWindow err:"<<e.what() << std::endl;
		exit(-1);
	}
	
	if(mWindow == NULL) {
        std::cerr<<"Could not create window: "<<SDL_GetError()<<std::endl;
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
        std::cerr<<"SDL_LoadBMP failed: "<<SDL_GetError()<<std::endl;
    }
	

    mBackground = SDL_CreateTextureFromSurface(mRenderer, bmp);
	
    SDL_FreeSurface(bmp);
}

void startStreaming()
{
	size_t pitch,ropitch;
	SDL_Rect dest,rodest;
	
	dest= getDestinationRect(source_width,source_height);
	pitch= source_width * sizeof(char) * BYTES;
	//纹理大小是jar游戏大小
	mTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_BGR565, SDL_TEXTUREACCESS_STREAMING, source_width, source_height);
	
	rodest= getDestinationRect(source_height,source_width);
	ropitch= source_height * sizeof(char) * BYTES;
	romTexture = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_BGR565, SDL_TEXTUREACCESS_STREAMING,  source_height,source_width);

	//loadBackground();
	
	size_t num_chars = source_width * source_height * BYTES;
	unsigned char* frame = new unsigned char[num_chars];
	unsigned char* tmp_frame = new unsigned char[num_chars];
	
	//从输入流里读取到frame
	while (capturing)
	{
		// Check hotkey hold duration
		if (hotkey_pressed && !hotkey_triggered_menu) {
			if (SDL_GetTicks() - hotkey_press_time >= 1000) {
				menu_active = !menu_active;
				if (menu_active) {
					c_menuSelectedIndex = 0;
					sendCommandToJava(0x01, 0); // CMD_OPEN_MENU
				} else {
					sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
				}
				hotkey_triggered_menu = true;
			}
		}

		if (menu_active) {
			SDL_RenderClear(mRenderer);
			draw_menu_ui(mRenderer);
			SDL_RenderPresent(mRenderer);
			SDL_Delay(16); // ~60fps
			continue;
		}

		int frame_state = updateFrameTimeout(num_chars, frame, 16);
		if (frame_state == 0) { // Timeout
			continue;
		}
		if (frame_state == -1) { // EOF or error
			if (!sendQuitEvent()) {
				break;
			}
		}
		if(rotate==1)
		{
			
			rot(frame,tmp_frame,source_width, source_height);
			drawFrame(tmp_frame, romTexture,ropitch, &rodest);
		}
		else if(rotate==2)
		{
			rot2(frame,tmp_frame,source_width, source_height);
			drawFrame(tmp_frame, romTexture,ropitch, &rodest);
		}
		else
		{
			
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
								//frame[t+2] = 0x00;
								break;
							case 2: 
								frame[t] = 0xFF; 
								frame[t+1] = 0xFF; 
								//frame[t+2] = 0xFF; 
								break;
						}
						
					}
				}
			}
			
			
			drawFrame(frame, mTexture,pitch, &dest);
		}
	}

	SDL_DestroyTexture(mTexture);
	SDL_DestroyTexture(romTexture);
	//SDL_DestroyTexture(mBackground);
	
	SDL_DestroyRenderer(mRenderer);
	
    SDL_DestroyWindow(mWindow);
	delete[] frame;
	delete[] tmp_frame;
}

void *startCapturing(void *args)
{
	int mod=0;
	int ignore=0;
	int isFirst=1;
	//SDL_EnableKeyRepeat(200, 20);
	while (capturing)
	{
		SDL_Event event;
		if (SDL_WaitEvent(&event))
		// while(SDL_PollEvent(&event)!= 0)
		{
			switch (event.type)
			{
				case SDL_QUIT:
					sendKey(-1, true);
					fflush(stdout);
					capturing = false;
					pthread_exit(NULL);
					break;
				case SDL_KEYDOWN:
				case SDL_KEYUP:
					if(event.key.repeat && isFirst)//重复按键
					{
						isFirst=0;
						continue;
					}
					
					if(event.key.repeat ==0 || event.type==SDL_KEYUP)
					{
						isFirst=1;
					}
				
					int key = event.key.keysym.sym;

					// --- Intercept/Handle SELECT/TAB (Hotkey) and Menu Mode (Keyboard / Miyoo Mini Gamepad) ---
					if (key != SDLK_TAB && key != SDLK_RCTRL && event.type == SDL_KEYDOWN) {
						hotkey_pressed = false;
					}

					if (key == SDLK_TAB || key == SDLK_RCTRL) {
						if (event.type == SDL_KEYDOWN) {
							if (!event.key.repeat) {
								if (menu_active) {
									menu_active = false;
									sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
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
									fflush(stdout);
								}
							}
						}
						break; // Intercept
					}

					if (menu_active) {
						if (event.type == SDL_KEYDOWN) {
							if (key == SDLK_UP) {
								c_menuSelectedIndex = (c_menuSelectedIndex - 1 + 8) % 8;
							} else if (key == SDLK_DOWN) {
								c_menuSelectedIndex = (c_menuSelectedIndex + 1) % 8;
							} else if (key == SDLK_LEFT) {
								handle_menu_change(false);
							} else if (key == SDLK_RIGHT) {
								handle_menu_change(true);
							} else if (key == SDLK_RETURN) { // Start key
								if (c_menuSelectedIndex == 7) {
									menu_active = false;
									sendCommandToJava(0x0A, 0); // CMD_KEY_CONFIG
								}
							} else if (key == SDLK_RCTRL || key == SDLK_ESCAPE) { // Select / Esc
								menu_active = false;
								sendCommandToJava(0x02, 0); // CMD_CLOSE_MENU
							}
						}
						break; // Intercept: don't send to Java
					}
					
					if (key == SDLK_ESCAPE) {
						sendKey(key, event.key.state == SDL_PRESSED);
						fflush(stdout);
						capturing = false;
						pthread_exit(NULL);
					}
					else if (key == SDLK_HOME) {
						sendKey(key, event.key.state == SDL_PRESSED);
						fflush(stdout);
						capturing = false;
						pthread_exit(NULL);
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
						
						
						if(mod && event.type == SDL_KEYDOWN)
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
							sendKey(key, event.key.state == SDL_PRESSED);
							fflush(stdout);
							continue;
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
						
						
						if(mod && event.type == SDL_KEYDOWN)
						{
							key=SDLK_x;//英文x，这里只要不冲突就行
							mod=0;
							use_mouse=1-use_mouse;//切换鼠标
							ignore=1;//忽略下次y键的释放(fb会导致下一次是按压)
						}
					}
					else if(key==SDLK_UP)//上
					{
						if(rotate==1)
						{
							key=SDLK_RIGHT;
						}
						else if(rotate==2)
						{
							key=SDLK_LEFT;
						}
						else
						{
							if(use_mouse && event.key.state == SDL_PRESSED)
							{
								if(joymouseY<6)
								{
									joymouseY=0;
								}
								else
								{
									joymouseY-=6;
								}
							}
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
						else
						{
							if(use_mouse && event.key.state == SDL_PRESSED)
							{
								if(joymouseY+6>=source_height-11)
								{
									joymouseY=source_height-11;
								}
								else
								{
									joymouseY+=6;
								}
							}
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
						else
						{
							if(use_mouse && event.key.state == SDL_PRESSED)
							{
								if(joymouseX<6)
								{
									joymouseX=0;
								}
								else
								{
									joymouseX-=6;
								}
							}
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
						else
						{
							if(use_mouse && event.key.state == SDL_PRESSED)
							{
								if(joymouseX+6>=source_width-8)
								{
									joymouseX=source_width-8;
								}
								else
								{
									joymouseX+=6;
								}
							}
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
						
						
						if(mod && event.type == SDL_KEYDOWN)
						{
							key=SDLK_c;//英文c，这里只要不冲突就行,但是这个c要发送到java
							mod=0;
							ignore=1;//(忽略下次释放)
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
					
					
					//按住select键
					if(event.type == SDL_KEYDOWN && event.key.keysym.sym == M_select){mod=1;}
					else if(event.type == SDL_KEYUP && event.key.keysym.sym == M_select){mod=0;}
					
					
					if(!use_mouse)
					{
						sendKey(key, event.key.state == SDL_PRESSED);
					}
					
					break;

			}
			fflush(stdout);
		}
	}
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
		std::cerr  << "打开文件失败" << std::endl;
        return -1;
    }
 
    // 确定文件长度
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
 
    // 读取文件内容到字符串
    char *data = (char*)malloc(length + 1);
    fread(data, 1, length, file);
    data[length] = '\0';
    fclose(file);
 
    // 解析JSON字符串
    cJSON *json = cJSON_Parse(data);
    if (json == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            fprintf(stderr, "解析json错误：%s\n", error_ptr);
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
		
		std::cerr << "解析json出错:"<<e.what() << std::endl;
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
	if ( argc != 3 ) {
		std::cerr << "参数错误" << std::endl;
		return 0;
	}
	source_width = atoi(argv[1]);
	source_height = atoi(argv[2]);
	
	loadConfig();
	init();
	
	if (pthread_create(&t_capturing, 0, &startCapturing, NULL))
	{
		std::cerr << "Unable to start thread, exiting ..." << std::endl;
		SDL_Quit();
		return 1;
	}

	startStreaming();
	pthread_join(t_capturing, NULL);
	SDL_ShowCursor(false);
	SDL_Quit();
	return 0;
}
