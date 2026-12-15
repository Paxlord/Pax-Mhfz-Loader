#pragma once
#include <Windows.h>
#include <vector>
#include <iostream>
#include <filesystem>
#include <string>
#include <MinHook.h>
#include <json.hpp>

#include "imgui/imgui.h"
#include "globals.h"
#include "mod.h"
#include "loader_api.h"
#include "pax_mod.h"

using json = nlohmann::json;

typedef Mod* ( *t_createMod)();
typedef void (*t_setDllAddy)(int);
typedef int (*t_setLoaderApi)(const PaxLoaderApi*);

extern PaxLoaderApi loader_api;

typedef struct {
	std::string name;
	std::string version;
} Mod_Config_List;

struct CMod {
	HMODULE module;
	PaxModInfo info;
	PaxModCallbacks callbacks;
};

class ModManager
{
private:
	std::vector<Mod*> mod_list;
	std::vector<HMODULE> mod_modules;
	std::vector<CMod> c_mod_list;
	std::vector<Mod_Config_List*> required, allowed;
	static ModManager* instance;
	ModManager();
public:
	static ModManager* GetInstance();
	const std::vector<Mod*>& GetModList();
	const std::vector<CMod>& GetCModList();
	const char* ModNameForModule(HMODULE module);
	const char* ModDisplayNameForModule(HMODULE module);
	void AttachAll();
	void DetachAll();
	void OnInitImGUIAll();
	void InitializeImGUI(ImGuiContext* ctx);
	void DrawModMenu();
	void DrawOverlay(bool show_menu);
	void HookUpdates();

	void LoadConfig();
	void ParseConfigArray(json config_json, std::string array_key, std::vector<Mod_Config_List*> &dest_array);
	bool CheckModValidity(const std::string& name, const std::string& version, int required_version);
	void CheckRequired();
};

