#include <Windows.h>
#include <intrin.h>
#include <string.h>
#include <stdio.h>
#include "patch.h"
#include "log.h"

struct Patch {
	HMODULE mod;
	DWORD address;
	int size;
};

static Patch patches[4096];
static int patch_count;

static void patch_module_name(HMODULE module, char* out, int out_size) {
	char path[MAX_PATH];
	GetModuleFileNameA(module, path, MAX_PATH);
	const char* name = strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path;
	strncpy_s(out, out_size, name, _TRUNCATE);
}

static void patch_describe(DWORD address, char* out, int out_size) {
	HMODULE module;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &module)) {
		snprintf(out, out_size, "0x%08X", address);
		return;
	}
	char name[MAX_PATH];
	patch_module_name(module, name, sizeof(name));
	snprintf(out, out_size, "%s+0x%X", name, address - (DWORD)module);
}

static void patch_record(void* caller, DWORD address, int size) {
	HMODULE mod;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)caller, &mod);

	char mod_name[MAX_PATH];
	char where[MAX_PATH + 32];
	patch_module_name(mod, mod_name, sizeof(mod_name));
	patch_describe(address, where, sizeof(where));
	log_line("%s patched %s (%d bytes)", mod_name, where, size);

	for (int i = 0; i < patch_count; i++) {
		Patch* other = &patches[i];
		if (other->mod == mod || address >= other->address + other->size || address + size <= other->address)
			continue;
		char other_name[MAX_PATH];
		patch_module_name(other->mod, other_name, sizeof(other_name));
		log_line("WARNING: %s and %s both patch %s", mod_name, other_name, where);
	}

	for (int i = 0; i < patch_count; i++) {
		if (patches[i].mod == mod && patches[i].address == address) {
			patches[i].size = size;
			return;
		}
	}
	if (patch_count < ARRAYSIZE(patches))
		patches[patch_count++] = { mod, address, size };
}

static void patch_detour(void* caller, BYTE opcode, void* address, void* target, int bytes_to_nop) {
	BYTE* p = (BYTE*)address;
	int size = 5 + bytes_to_nop;
	DWORD old_protect;
	VirtualProtect(p, size, PAGE_EXECUTE_READWRITE, &old_protect);
	p[0] = opcode;
	*(DWORD*)(p + 1) = (DWORD)target - (DWORD)p - 5;
	memset(p + 5, 0x90, bytes_to_nop);
	VirtualProtect(p, size, old_protect, &old_protect);
	FlushInstructionCache(GetCurrentProcess(), p, size);
	patch_record(caller, (DWORD)p, size);
}

void patch_write_bytes(void* address, const void* bytes, int size) {
	DWORD old_protect;
	VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &old_protect);
	memcpy(address, bytes, size);
	VirtualProtect(address, size, old_protect, &old_protect);
	FlushInstructionCache(GetCurrentProcess(), address, size);
	patch_record(_ReturnAddress(), (DWORD)address, size);
}

void patch_detour_jmp(void* address, void* target, int bytes_to_nop) {
	patch_detour(_ReturnAddress(), 0xE9, address, target, bytes_to_nop);
}

void patch_detour_call(void* address, void* target, int bytes_to_nop) {
	patch_detour(_ReturnAddress(), 0xE8, address, target, bytes_to_nop);
}
