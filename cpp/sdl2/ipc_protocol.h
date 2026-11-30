#pragma once

#include <SDL2/SDL.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/select.h>
#include <errno.h>
#include <algorithm>

extern int source_width;
extern int source_height;
extern int display_width;
extern int display_height;
extern float cursor_x;
extern float cursor_y;
extern bool use_mouse;
extern SDL_Rect g_dest;

static pthread_mutex_t g_pipe_stderr_mutex = PTHREAD_MUTEX_INITIALIZER;

inline void sendTouchEvent(int x, int y, bool pressed)
{
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (source_width > 0 && x >= source_width) x = source_width - 1;
	if (source_height > 0 && y >= source_height) y = source_height - 1;

	unsigned char bytes[5];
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

inline void sendKey(int key, bool pressed)
{
	unsigned char bytes[5];
	bytes[0] = (char)((use_mouse << 4) | pressed);
	
	if (use_mouse) {
		int mx = (int)cursor_x;
		int my = (int)cursor_y;
		bytes[1] = (char)(mx >> 8 & 0xFF);
		bytes[2] = (char)(mx & 0xFF);
		bytes[3] = (char)(my >> 8 & 0xFF);
		bytes[4] = (char)(my & 0xFF);
	} else {
		bytes[1] = (char)(key >> 24 & 0xFF);
		bytes[2] = (char)(key >> 16 & 0xFF);
		bytes[3] = (char)(key >> 8 & 0xFF);
		bytes[4] = (char)(key & 0xFF);
	}
	
	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

inline void sendCommandToJava(unsigned char cmd_id, int value)
{
	unsigned char bytes[5];
	bytes[0] = 0x20;
	bytes[1] = cmd_id;
	bytes[2] = (unsigned char)(value >> 16 & 0xFF);
	bytes[3] = (unsigned char)(value >> 8 & 0xFF);
	bytes[4] = (unsigned char)(value & 0xFF);
	
	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

inline void sendKbChar(char c)
{
	unsigned char bytes[5];
	bytes[0] = 0x30;
	bytes[1] = (unsigned char)c;
	bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

inline void sendKbAction(int action)
{
	unsigned char bytes[5];
	bytes[0] = 0x40;
	bytes[1] = (unsigned char)action;
	bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
	pthread_mutex_lock(&g_pipe_stderr_mutex);
	fwrite(&bytes, sizeof(char), 5, stderr);
	fflush(stderr);
	pthread_mutex_unlock(&g_pipe_stderr_mutex);
}

inline bool sendQuitEvent()
{
	SDL_Event* quit = new SDL_Event();
	quit->type = SDL_QUIT;
	SDL_PushEvent(quit);
	return true;
}

inline SDL_Rect getDestinationRect(int src_w, int src_h)
{
	double scale = std::min((double)display_width / src_w, (double)display_height / src_h);
	int w = (int)(src_w * scale);
	int h = (int)(src_h * scale);
	g_dest = { (display_width - w) / 2, (display_height - h) / 2, w, h };
	return g_dest;
}

inline int readExactTimeout(unsigned char* buffer, size_t count, int timeout_ms)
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

inline int readFrameHeaderSync(unsigned char header[8], int timeout_ms)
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

inline int updateFrameTimeout(size_t num_chars, unsigned char* buffer, int timeout_ms)
{
	return readExactTimeout(buffer, num_chars, timeout_ms);
}
