#pragma once

enum {
	PAX_HGE = 1,
	PAX_LGE = 2,
};

struct PaxLoaderApi {
	int edition;
	void (*WriteBytes)(void* address, const void* bytes, int size);
	void (*DetourJMP)(void* address, void* target, int bytes_to_nop);
	void (*DetourCall)(void* address, void* target, int bytes_to_nop);
};
