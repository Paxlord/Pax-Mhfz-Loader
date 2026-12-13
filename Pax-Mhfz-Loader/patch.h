#pragma once
#include <Windows.h>

struct Patch {
	HMODULE mod;
	DWORD address;
	int size;
};

extern Patch patches[4096];
extern int patch_count;

void patch_write_bytes(void* address, const void* bytes, int size);
void patch_detour_jmp(void* address, void* target, int bytes_to_nop);
void patch_detour_call(void* address, void* target, int bytes_to_nop);
