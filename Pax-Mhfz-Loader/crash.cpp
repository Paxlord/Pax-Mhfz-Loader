#include <Windows.h>
#include <DbgHelp.h>
#include <Psapi.h>
#include <stdio.h>
#include <stdarg.h>
#include "crash.h"
#include "globals.h"
#include "log.h"
#include "patch.h"

#pragma comment(lib, "dbghelp.lib")

static DWORD crash_game_thread;
static LONG crash_entered;
static EXCEPTION_POINTERS* crash_info;
static DWORD crash_thread;
static char crash_path[MAX_PATH];
static char crash_text[64 * 1024];
static int crash_text_len;

void crash_note_game_thread() {
	crash_game_thread = GetCurrentThreadId();
}

static void crash_print(const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);
	int written = vsnprintf(crash_text + crash_text_len, sizeof(crash_text) - crash_text_len, fmt, args);
	va_end(args);
	if (written > 0)
		crash_text_len += written;
	if (crash_text_len > (int)sizeof(crash_text) - 1)
		crash_text_len = sizeof(crash_text) - 1;
}

static const char* crash_code_name(DWORD code) {
	switch (code) {
	case EXCEPTION_ACCESS_VIOLATION: return "ACCESS_VIOLATION";
	case EXCEPTION_ILLEGAL_INSTRUCTION: return "ILLEGAL_INSTRUCTION";
	case EXCEPTION_PRIV_INSTRUCTION: return "PRIV_INSTRUCTION";
	case EXCEPTION_INT_DIVIDE_BY_ZERO: return "INT_DIVIDE_BY_ZERO";
	case EXCEPTION_STACK_OVERFLOW: return "STACK_OVERFLOW";
	case EXCEPTION_BREAKPOINT: return "BREAKPOINT";
	case EXCEPTION_IN_PAGE_ERROR: return "IN_PAGE_ERROR";
	case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "FLT_DIVIDE_BY_ZERO";
	case EXCEPTION_FLT_INVALID_OPERATION: return "FLT_INVALID_OPERATION";
	case 0xC0000409: return "STACK_BUFFER_OVERRUN";
	case 0xC0000374: return "HEAP_CORRUPTION";
	case 0xE06D7363: return "C++ EXCEPTION";
	}
	return "UNKNOWN";
}

static void crash_module_name(HMODULE module, char* out, int out_size) {
	char path[MAX_PATH];
	GetModuleFileNameA(module, path, MAX_PATH);
	const char* name = strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path;
	strncpy_s(out, out_size, name, _TRUNCATE);
}

static void crash_describe(DWORD addr, char* out, int out_size) {
	HMODULE module;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)addr, &module)) {
		snprintf(out, out_size, "0x%08X", addr);
		return;
	}

	char name[MAX_PATH];
	crash_module_name(module, name, sizeof(name));
	int len = snprintf(out, out_size, "%s+0x%X", name, addr - (DWORD)module);

	char symbol_buffer[sizeof(SYMBOL_INFO) + 256];
	SYMBOL_INFO* symbol = (SYMBOL_INFO*)symbol_buffer;
	symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
	symbol->MaxNameLen = 255;
	DWORD64 displacement = 0;
	if (SymFromAddr(GetCurrentProcess(), addr, &displacement, symbol))
		snprintf(out + len, out_size - len, " (%s+0x%llX)", symbol->Name, displacement);
}

static const char* crash_thread_name(DWORD tid) {
	if (tid == crash_game_thread) return "game thread";
	if (tid == GetWindowThreadProcessId(*(HWND*)OffsetByDll(anchors->hwnd), NULL)) return "window thread";
	return "other thread";
}

static void crash_print_patch(const char* prefix, Patch* patch) {
	char mod[MAX_PATH];
	char where[512];
	crash_module_name(patch->mod, mod, sizeof(mod));
	crash_describe(patch->address, where, sizeof(where));
	crash_print("%s%s patched %s (%d bytes)\n", prefix, mod, where, patch->size);
}

static void crash_print_patches_near(DWORD addr) {
	for (int i = 0; i < patch_count; i++) {
		Patch* patch = &patches[i];
		if (addr >= patch->address && addr < patch->address + patch->size)
			crash_print_patch("  inside a patch: ", patch);
		else if (addr >= patch->address + patch->size && addr < patch->address + patch->size + 16)
			crash_print_patch("  just after a patch: ", patch);
	}
}

static bool crash_is_code(DWORD addr) {
	MEMORY_BASIC_INFORMATION mbi;
	if (!VirtualQuery((void*)addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT || mbi.Type != MEM_IMAGE)
		return false;
	return (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

static bool crash_is_return_address(DWORD addr) {
	if (!crash_is_code(addr) || !crash_is_code(addr - 7))
		return false;
	BYTE* p = (BYTE*)addr;
	if (p[-5] == 0xE8)
		return true;
	for (int len = 2; len <= 7; len++) {
		if (p[-len] == 0xFF && (p[-len + 1] & 0x38) == 0x10)
			return true;
	}
	return false;
}

static void crash_print_stack(CONTEXT* ctx) {
	HANDLE process = GetCurrentProcess();
	char where[512];

	crash_print("\nstack trace\n");
	CONTEXT walk_ctx = *ctx;
	STACKFRAME64 frame = {};
	frame.AddrPC.Offset = walk_ctx.Eip;
	frame.AddrPC.Mode = AddrModeFlat;
	frame.AddrFrame.Offset = walk_ctx.Ebp;
	frame.AddrFrame.Mode = AddrModeFlat;
	frame.AddrStack.Offset = walk_ctx.Esp;
	frame.AddrStack.Mode = AddrModeFlat;
	HANDLE thread = OpenThread(THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, crash_thread);
	for (int i = 0; i < 48; i++) {
		if (!StackWalk64(IMAGE_FILE_MACHINE_I386, process, thread, &frame, &walk_ctx, NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL))
			break;
		if (!frame.AddrPC.Offset)
			break;
		crash_describe((DWORD)frame.AddrPC.Offset, where, sizeof(where));
		crash_print("  %2d  %s\n", i, where);
	}
	if (thread)
		CloseHandle(thread);

	crash_print("\nreturn addresses found on the stack\n");
	MEMORY_BASIC_INFORMATION stack;
	VirtualQuery((void*)ctx->Esp, &stack, sizeof(stack));
	DWORD* sp = (DWORD*)ctx->Esp;
	DWORD* stack_end = (DWORD*)((BYTE*)stack.BaseAddress + stack.RegionSize);
	int found = 0;
	for (DWORD* p = sp; p < stack_end && p < sp + 2048 && found < 40; p++) {
		if (!crash_is_return_address(*p))
			continue;
		crash_describe(*p, where, sizeof(where));
		crash_print("  esp+0x%04X  %s\n", (DWORD)((BYTE*)p - (BYTE*)sp), where);
		found++;
	}
}

static void crash_build_report() {
	EXCEPTION_RECORD* record = crash_info->ExceptionRecord;
	CONTEXT* ctx = crash_info->ContextRecord;
	HANDLE process = GetCurrentProcess();
	char where[512];

	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
	SymInitialize(process, ".;.\\mods", TRUE);

	crash_print("Pax MHFZ loader crash report\n");
	crash_print("loader version %d, %s at 0x%08X\n\n", VERSION, anchors->dll_name, mhfdll_addy);

	crash_describe((DWORD)record->ExceptionAddress, where, sizeof(where));
	crash_print("exception 0x%08X %s at %s\n", record->ExceptionCode, crash_code_name(record->ExceptionCode), where);
	if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) {
		const char* kind = record->ExceptionInformation[0] == 0 ? "reading" : record->ExceptionInformation[0] == 1 ? "writing" : "executing";
		crash_print("  %s address 0x%08X\n", kind, (DWORD)record->ExceptionInformation[1]);
	}
	crash_print("thread %lu (%s)\n", crash_thread, crash_thread_name(crash_thread));
	crash_print_patches_near((DWORD)record->ExceptionAddress);

	crash_print("\nregisters\n");
	crash_print("  eax=%08X ebx=%08X ecx=%08X edx=%08X\n", ctx->Eax, ctx->Ebx, ctx->Ecx, ctx->Edx);
	crash_print("  esi=%08X edi=%08X ebp=%08X esp=%08X\n", ctx->Esi, ctx->Edi, ctx->Ebp, ctx->Esp);
	crash_print("  eip=%08X eflags=%08X\n", ctx->Eip, ctx->EFlags);

	crash_print_stack(ctx);

	crash_print("\npatches (%d)\n", patch_count);
	for (int i = 0; i < patch_count; i++)
		crash_print_patch("  ", &patches[i]);

	crash_print("\nmodules\n");
	HMODULE modules[512];
	DWORD needed;
	EnumProcessModules(process, modules, sizeof(modules), &needed);
	for (DWORD i = 0; i < needed / sizeof(HMODULE) && i < ARRAYSIZE(modules); i++) {
		MODULEINFO info;
		char path[MAX_PATH];
		GetModuleInformation(process, modules[i], &info, sizeof(info));
		GetModuleFileNameA(modules[i], path, MAX_PATH);
		crash_print("  %08X-%08X %s\n", (DWORD)info.lpBaseOfDll, (DWORD)info.lpBaseOfDll + info.SizeOfImage, path);
	}

	SymCleanup(process);
}

static DWORD WINAPI crash_write(LPVOID) {
	SYSTEMTIME now;
	GetLocalTime(&now);
	CreateDirectoryA("crashes", NULL);
	char stamp[64];
	snprintf(stamp, sizeof(stamp), "crashes\\crash-%04d%02d%02d-%02d%02d%02d", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);

	crash_build_report();

	snprintf(crash_path, sizeof(crash_path), "%s.log", stamp);
	HANDLE file = CreateFileA(crash_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
	DWORD written;
	WriteFile(file, crash_text, crash_text_len, &written, NULL);
	CloseHandle(file);

	char dump_path[MAX_PATH];
	snprintf(dump_path, sizeof(dump_path), "%s.dmp", stamp);
	HANDLE dump = CreateFileA(dump_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
	MINIDUMP_EXCEPTION_INFORMATION exception = { crash_thread, crash_info, FALSE };
	MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump, (MINIDUMP_TYPE)(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo), &exception, NULL, NULL);
	CloseHandle(dump);

	log_line("Crash: %s, report written to %s", crash_code_name(crash_info->ExceptionRecord->ExceptionCode), crash_path);
	return 0;
}

static LONG WINAPI crash_filter(EXCEPTION_POINTERS* info) {
	if (InterlockedExchange(&crash_entered, 1))
		return EXCEPTION_CONTINUE_SEARCH;

	crash_info = info;
	crash_thread = GetCurrentThreadId();
	HANDLE writer = CreateThread(NULL, 0, crash_write, NULL, 0, NULL);
	WaitForSingleObject(writer, 30000);

	char message[512];
	snprintf(message, sizeof(message), "Monster Hunter Frontier crashed.\n\nA crash report was written to:\n%s\n\nPlease send it, along with paxloader.log, when reporting the crash.", crash_path);
	MessageBoxA(NULL, message, "Pax MHFZ loader", MB_ICONERROR | MB_OK | MB_TOPMOST);
	return EXCEPTION_CONTINUE_SEARCH;
}

static LPTOP_LEVEL_EXCEPTION_FILTER WINAPI crash_keep_filter(LPTOP_LEVEL_EXCEPTION_FILTER filter) {
	return crash_filter;
}

void crash_install() {
	SetUnhandledExceptionFilter(crash_filter);

	void** game_set_filter = (void**)OffsetByDll(anchors->set_filter_import);
	DWORD old_protect;
	VirtualProtect(game_set_filter, sizeof(void*), PAGE_READWRITE, &old_protect);
	*game_set_filter = (void*)crash_keep_filter;
	VirtualProtect(game_set_filter, sizeof(void*), old_protect, &old_protect);
	log_line("Crash handler installed");
}
