#pragma once
#include "loader_api.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PaxModInfo {
	const char* name;
	const char* display_name;
	const char* version;
	int required_loader_version;
	int editions;
} PaxModInfo;

typedef struct PaxModCallbacks {
	void (*attach)(void);
	void (*update_quest)(void);
	void (*update_lobby)(void);
} PaxModCallbacks;

typedef void (*PaxModInit)(const PaxLoaderApi* api, PaxModInfo* info, PaxModCallbacks* callbacks);

#ifdef __cplusplus
}
#endif
