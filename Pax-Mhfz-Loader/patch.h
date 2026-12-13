#pragma once

void patch_write_bytes(void* address, const void* bytes, int size);
void patch_detour_jmp(void* address, void* target, int bytes_to_nop);
void patch_detour_call(void* address, void* target, int bytes_to_nop);
