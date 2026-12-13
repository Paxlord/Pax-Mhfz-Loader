#pragma once
#include <stdint.h>

enum {
	PAX_HGE = 1,
	PAX_LGE = 2,
};

typedef struct PaxLoaderApi {
	int edition;
	void (*WriteBytes)(void* address, const void* bytes, int size);
	void (*DetourJMP)(void* address, void* target, int bytes_to_nop);
	void (*DetourCall)(void* address, void* target, int bytes_to_nop);
	uintptr_t game_base;
	void (*AddToggle)(const char* label, const char* description, int* value, void (*changed)(int value));
	void (*AddChoice)(const char* label, const char* description, int* value, const char* const* choices, int count, void (*changed)(int value));
	void (*AddNumber)(const char* label, const char* description, int* value, int min, int max, int step, void (*changed)(int value));
} PaxLoaderApi;
