#pragma once
#include <Windows.h>

enum {
	SETTING_TOGGLE,
	SETTING_CHOICE,
	SETTING_NUMBER,
};

struct Setting {
	HMODULE mod;
	int type;
	const char* label;
	const char* description;
	int* value;
	const char* const* choices;
	int count;
	int min;
	int max;
	int step;
	void (*changed)(int value);
};

extern Setting settings[256];
extern int setting_count;

void settings_add_toggle(const char* label, const char* description, int* value, void (*changed)(int value));
void settings_add_choice(const char* label, const char* description, int* value, const char* const* choices, int count, void (*changed)(int value));
void settings_add_number(const char* label, const char* description, int* value, int min, int max, int step, void (*changed)(int value));
void settings_set(int index, int value);
