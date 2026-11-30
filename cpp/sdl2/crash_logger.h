#pragma once

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <pthread.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <dirent.h>
#include <signal.h>
#include <unistd.h>
#include <cstdarg>
#include <cstring>
#include <limits.h>

#if defined(__linux__) && !defined(__ANDROID__)
#include <execinfo.h>
#endif

#include <fcntl.h>

// Forward declaration of session variables used in logging
extern int c_sessionIndex;
extern std::vector<std::string> c_sessionNames;

static char g_session_log_path[256] = {0};
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;

inline void log_session_event(const char* tag, const char* actor, const char* format, ...)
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

	if (g_session_log_path[0] != '\0') {
		FILE* f = fopen(g_session_log_path, "a");
		if (f) {
			fputs(full_line, f);
			fflush(f);
			fclose(f);
		}
	}
	pthread_mutex_unlock(&g_log_mutex);
}

inline void init_session_logger()
{
	mkdir("logs", 0777);

	time_t now = time(NULL);
	char time_str[64];
	struct tm tm_info;
	localtime_r(&now, &tm_info);
	strftime(time_str, sizeof(time_str), "%Y%m%d_%H%M%S", &tm_info);

	snprintf(g_session_log_path, sizeof(g_session_log_path), "logs/session_%s.log", time_str);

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
	if (realpath(g_session_log_path, abs_buf)) {
		setenv("FREEJ2ME_SESSION_LOG", abs_buf, 1);
	} else {
		setenv("FREEJ2ME_SESSION_LOG", g_session_log_path, 1);
	}
}

// Crash Logger for SDL2 Core
inline void log_sdl_crash(const char* title, const char* details)
{
	log_session_event("CRASH_ERROR", "Native", "%s: %s", title ? title : "SDL Core", details ? details : "");
}

inline void sdl_crash_signal_handler(int sig, siginfo_t *info, void *context)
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

	char crash_msg[512];
	int len = snprintf(crash_msg, sizeof(crash_msg),
		"[CRASH_ERROR] [Native] Fatal Signal: %s (Code: %d) at address: %p\n",
		sig_name, sig, info ? info->si_addr : 0);

	if (len > 0) {
		write(STDERR_FILENO, crash_msg, len);
		if (g_session_log_path[0] != '\0') {
			int fd = open(g_session_log_path, O_WRONLY | O_CREAT | O_APPEND, 0644);
			if (fd >= 0) {
				write(fd, crash_msg, len);
				close(fd);
			}
		}
		int fd_crash = open("logs/crash.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
		if (fd_crash >= 0) {
			write(fd_crash, crash_msg, len);
			close(fd_crash);
		}
	}

	signal(sig, SIG_DFL);
	raise(sig);
}

inline void setup_crash_signals()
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
