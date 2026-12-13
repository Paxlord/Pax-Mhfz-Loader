#include <Windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <share.h>
#include <iostream>
#include "color.hpp"
#include "log.h"

static CRITICAL_SECTION log_lock;
static FILE* log_file;

void log_open() {
	InitializeCriticalSection(&log_lock);
	log_file = _fsopen("paxloader.log", "w", _SH_DENYWR);
}

void log_line(const char* fmt, ...) {
	char text[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(text, sizeof(text), fmt, args);
	va_end(args);

	SYSTEMTIME now;
	GetLocalTime(&now);

	EnterCriticalSection(&log_lock);
	std::cout << dye::yellow("[MODLOADER] ") << text << std::endl;
	if (log_file) {
		fprintf(log_file, "%02d:%02d:%02d.%03d %s\n", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, text);
		fflush(log_file);
	}
	LeaveCriticalSection(&log_lock);
}
