#pragma once
#include "color.hpp"

#include "log.h"

#define DEBUG_LOG(msg) log_line(msg)

struct GameAnchors {
	const char* dll_name;
	int game2;
	int stage_struct;
	int d3d_device;
	int hwnd;
	int set_filter_import;
	int end_scene_slot;
	int reset_slot;
	int lobby_task;
};

inline const GameAnchors HGE_ANCHORS = { "mhfo-hd.dll", 0x89BE10, 0xE7FFF3C, 0xE811A3C, 0xE811A38, 0x15D2104, 42, 16, 0x89D790 };
inline const GameAnchors LGE_ANCHORS = { "mhfo.dll", 0x880360, 0x5BC830C, 0x5BD9E0C, 0x5BD9E08, 0x15DD1F4, 35, 14, 0x881CC0 };

inline const GameAnchors* anchors = &HGE_ANCHORS;
inline int mhfdll_addy = 0;
inline const int VERSION = 4;

inline int OffsetByDll(int addy) {
	return addy + mhfdll_addy;
}