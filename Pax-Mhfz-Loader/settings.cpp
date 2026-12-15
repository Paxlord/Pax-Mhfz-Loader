#include <intrin.h>
#include <stdlib.h>
#include <string>
#include <ini.h>
#include "settings.h"
#include "ModManager.h"
#include "log.h"

Setting settings[256];
int setting_count;

static int settings_clamp(Setting* setting, int value) {
	if (setting->type == SETTING_TOGGLE)
		return value != 0;
	if (setting->type == SETTING_CHOICE)
		return value < 0 ? 0 : value >= setting->count ? setting->count - 1 : value;
	return value < setting->min ? setting->min : value > setting->max ? setting->max : value;
}

static void settings_add(void* caller, Setting setting) {
	if (setting_count == ARRAYSIZE(settings))
		return;

	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)caller, &setting.mod);
	Setting* added = &settings[setting_count++];
	*added = setting;

	const char* mod_name = ModManager::GetInstance()->ModNameForModule(added->mod);
	mINI::INIFile file("./paxloader.ini");
	mINI::INIStructure ini;
	file.read(ini);
	std::string saved = ini.get(mod_name).get(added->label);
	if (!saved.empty())
		*added->value = settings_clamp(added, atoi(saved.c_str()));
	log_line("%s setting '%s' = %d", mod_name, added->label, *added->value);
}

void settings_add_toggle(const char* label, const char* description, int* value, void (*changed)(int value)) {
	Setting setting = {};
	setting.type = SETTING_TOGGLE;
	setting.label = label;
	setting.description = description;
	setting.value = value;
	setting.changed = changed;
	settings_add(_ReturnAddress(), setting);
}

void settings_add_choice(const char* label, const char* description, int* value, const char* const* choices, int count, void (*changed)(int value)) {
	Setting setting = {};
	setting.type = SETTING_CHOICE;
	setting.label = label;
	setting.description = description;
	setting.value = value;
	setting.choices = choices;
	setting.count = count;
	setting.changed = changed;
	settings_add(_ReturnAddress(), setting);
}

void settings_add_number(const char* label, const char* description, int* value, int min, int max, int step, void (*changed)(int value)) {
	Setting setting = {};
	setting.type = SETTING_NUMBER;
	setting.label = label;
	setting.description = description;
	setting.value = value;
	setting.min = min;
	setting.max = max;
	setting.step = step;
	setting.changed = changed;
	settings_add(_ReturnAddress(), setting);
}

void settings_set(int index, int value) {
	Setting* setting = &settings[index];
	value = settings_clamp(setting, value);
	if (value == *setting->value)
		return;

	*setting->value = value;
	mINI::INIFile file("./paxloader.ini");
	mINI::INIStructure ini;
	file.read(ini);
	ini[ModManager::GetInstance()->ModNameForModule(setting->mod)][setting->label] = std::to_string(value);
	file.write(ini, true);

	if (setting->changed)
		setting->changed(value);
}
