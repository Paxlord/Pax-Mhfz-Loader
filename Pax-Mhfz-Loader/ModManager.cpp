#include "ModManager.h"
#include "color.hpp"
#include "imgui_injection.h"
#include "patch.h"
#include "settings.h"
#include <ini.h>

#include <fstream>
#include <typeinfo>
#include <unordered_set>
#include <map>
	
namespace fs = std::filesystem;
bool dont_show = false;
PaxLoaderApi loader_api = { PAX_HGE, patch_write_bytes, patch_detour_jmp, patch_detour_call, 0, settings_add_toggle, settings_add_choice, settings_add_number };

typedef int(__cdecl* game_core)();
game_core gc;

int hk_game_core() {
	
	for (const auto& mod : ModManager::GetInstance()->GetModList()) {
		mod->OnUpdateQuest();
	}

	for (const auto& c_mod : ModManager::GetInstance()->GetCModList()) {
		if (c_mod.callbacks.update_quest)
			c_mod.callbacks.update_quest();
	}

	return gc();
}

static void* original_lobby_task;

static void __cdecl lobby_update() {
	for (const auto& c_mod : ModManager::GetInstance()->GetCModList()) {
		if (c_mod.callbacks.update_lobby)
			c_mod.callbacks.update_lobby();
	}
}

static void __declspec(naked) hk_lobby_task() {
	__asm {
		pushad
		sub esp, 16
		movdqu [esp], xmm0
		mov eax, [esp + 52]
		cmp byte ptr [eax + 8], 2
		jne done
		call lobby_update
	done:
		movdqu xmm0, [esp]
		add esp, 16
		popad
		jmp original_lobby_task
	}
}

ModManager* ModManager::instance = nullptr;

ModManager* ModManager::GetInstance() {
	if (!instance) {
		instance = new ModManager();
	}
	return instance;
}

const std::vector<Mod*>& ModManager::GetModList() {
	return mod_list;
}

const std::vector<CMod>& ModManager::GetCModList() {
	return c_mod_list;
}

const char* ModManager::ModNameForModule(HMODULE module) {
	for (size_t i = 0; i < mod_modules.size(); i++) {
		if (mod_modules[i] == module)
			return mod_list[i]->name.c_str();
	}
	for (const auto& c_mod : c_mod_list) {
		if (c_mod.module == module)
			return c_mod.info.name;
	}
	return "unknown";
}

const char* ModManager::ModDisplayNameForModule(HMODULE module) {
	for (const auto& c_mod : c_mod_list) {
		if (c_mod.module == module && c_mod.info.display_name)
			return c_mod.info.display_name;
	}
	return ModNameForModule(module);
}

void LoadINIConfig() {
	mINI::INIFile imgui("./paxloader.ini");
	mINI::INIStructure ini_imgui;

	imgui.read(ini_imgui);

	auto dont_show_val = ini_imgui.get("Mod Menu Config").get("dont_show");
	if (!dont_show_val.empty())
		dont_show = std::stoi(dont_show_val) != 0;
	log_line("Done with INI config file...");
}


ModManager::ModManager() {

	LoadConfig();
	LoadINIConfig();

	std::string mod_folder = "./mods";

	if (!fs::exists(fs::status(mod_folder))) return;
	log_line("Found mod folder. Parsing...");
	for (const auto& entry : fs::directory_iterator(mod_folder)) {
		DEBUG_LOG("========PARSING FILE========");
		DEBUG_LOG("Evaluating file extension...");
		std::string file_extension = entry.path().extension().generic_string();
		if (file_extension != ".dll") continue;
		DEBUG_LOG("Found DLL... Converting to absolute path...");
		std::string absolute_path = fs::absolute(entry.path()).generic_string();
		
		DEBUG_LOG("Loading Library");
		HMODULE dll_handle = LoadLibrary(absolute_path.c_str());
		if (!dll_handle) {
			log_line("Error while loading dll : '%s' Skipping...", absolute_path.c_str());
			continue;
		}
		
		PaxModInit pax_mod_init = (PaxModInit)(GetProcAddress(dll_handle, "pax_mod_init"));
		if (pax_mod_init) {
			CMod c_mod = {};
			c_mod.module = dll_handle;
			pax_mod_init(&loader_api, &c_mod.info, &c_mod.callbacks);
			log_line("Found C mod : %s at path : %s", c_mod.info.name, absolute_path.c_str());
			if (!(c_mod.info.editions & loader_api.edition)) {
				log_line("'%s' does not support this game edition, skipping...", absolute_path.c_str());
				FreeLibrary(dll_handle);
				continue;
			}
			if (CheckModValidity(c_mod.info.name, c_mod.info.version, c_mod.info.required_loader_version))
				c_mod_list.push_back(c_mod);
			continue;
		}

		DEBUG_LOG("Get Proc Address...");
		t_createMod createMod = (t_createMod)(GetProcAddress(dll_handle, "createMod"));
		t_setDllAddy setDllAddy = (t_setDllAddy)(GetProcAddress(dll_handle, "setDllAddress"));

		if (!createMod || !setDllAddy) {
			log_line("GetProcAddress Failed %lu", GetLastError());
			continue;
		}

		DEBUG_LOG("Passing dll context...");
		setDllAddy(mhfdll_addy);

		t_setLoaderApi setLoaderApi = (t_setLoaderApi)(GetProcAddress(dll_handle, "setLoaderApi"));
		int editions = setLoaderApi ? setLoaderApi(&loader_api) : PAX_HGE;
		if (!(editions & loader_api.edition)) {
			log_line("'%s' does not support this game edition, skipping...", absolute_path.c_str());
			FreeLibrary(dll_handle);
			continue;
		}

		DEBUG_LOG("Creating Instance...");
		Mod* mod = createMod();
		if (!mod) {
			log_line("Error while creating mod instance %lu", GetLastError());
			continue;
		}

		log_line("Found mod : %s at path : %s", mod->name.c_str(), absolute_path.c_str());
		if(CheckModValidity(mod->name, mod->version, mod->required_version)) {
			mod_list.push_back(mod);
			mod_modules.push_back(dll_handle);
		}
	}

	CheckRequired();

}

void ModManager::LoadConfig() {
	log_line("Loading json config file...");

	std::ifstream f("config.json");
	if (f.fail()) {
		log_line("Did not find any json file, skipping...");
		return;
	}

	json config_json = json::parse(f, nullptr, false, true);
	if (config_json.is_discarded()) {
		log_line("config.json is not valid json, ignoring it");
		return;
	}

	ParseConfigArray(config_json, "required", required);
	ParseConfigArray(config_json, "allowed", allowed);

	log_line("Required items:");
	for (const auto& req : required) {
		log_line("%s: %s", req->name.c_str(), req->version.c_str());
	}

	log_line("Allowed items:");
	for (const auto& allow : allowed) {
		log_line("%s: %s", allow->name.c_str(), allow->version.c_str());
	}

	f.close();
	log_line("Done with json config file...");
}

void ModManager::AttachAll() {
	for (const auto& mod : mod_list) {
		mod->OnAttach();
	}
	for (const auto& c_mod : c_mod_list) {
		if (c_mod.callbacks.attach)
			c_mod.callbacks.attach();
	}
	log_line("Attached %d mods successfully.", (int)(mod_list.size() + c_mod_list.size()));

}

void ModManager::DetachAll() {

}

void ModManager::OnInitImGUIAll() {
	for (const auto& mod : mod_list) {
		mod->OnImGUIInit();
	}
}

void ModManager::DrawModMenu() {
	ImGui::Begin("Mod Menu");
	ImGui::Text("Press F12 to hide/show the menu!");

	if (ImGui::Checkbox("Hide on startup", &dont_show)) {
		mINI::INIFile imgui("./paxloader.ini");
		mINI::INIStructure ini_imgui;
		imgui.read(ini_imgui);
		ini_imgui["Mod Menu Config"]["dont_show"] = dont_show ? "1" : "0";
		imgui.write(ini_imgui, true);
	}

	if (ImGui::CollapsingHeader("Mod List")) {
		ImGui::Text("%d Active mods", (int)(mod_list.size() + c_mod_list.size()));
		for (const auto& mod : mod_list) {
			ImGui::Text("%s - v.%s", mod->name.c_str(), mod->version.c_str());
		}
		for (const auto& c_mod : c_mod_list) {
			ImGui::Text("%s - v.%s", c_mod.info.name, c_mod.info.version);
		}
	}

	for (const auto& mod: mod_list) {
		mod->DrawModMenu();
	}
	ImGui::End();
}

void ModManager::DrawOverlay(bool show_menu) {
	for (const auto& mod : mod_list) {
		mod->DrawUI(show_menu);
	}
}

void ModManager::InitializeImGUI(ImGuiContext* ctx) {
	for (const auto& mod : mod_list) {
		mod->InitImGUIContext(ctx);
		mod->SetCreateImageData(loader_api.edition == PAX_LGE ? IMGuiInjection::CreateDx8Tex : IMGuiInjection::CreateDx9Tex);
	}
}

void ModManager::HookUpdates() {
	MH_CreateHook((LPVOID)OffsetByDll(anchors->game2), (LPVOID)hk_game_core, (LPVOID*)&gc);
	MH_EnableHook((LPVOID)OffsetByDll(anchors->game2));

	MH_STATUS lobby = MH_CreateHook((LPVOID)OffsetByDll(anchors->lobby_task), (LPVOID)hk_lobby_task, &original_lobby_task);
	MH_EnableHook((LPVOID)OffsetByDll(anchors->lobby_task));
	log_line("Lobby update hook: %s", MH_StatusToString(lobby));
}

void ModManager::ParseConfigArray(json config_json, std::string array_key, std::vector<Mod_Config_List*> &dest_array) {
	if (config_json.contains(array_key) && config_json[array_key].is_array()) {
		for (const auto& item : config_json[array_key]) {
			Mod_Config_List* mod_conf = new Mod_Config_List();
			mod_conf->name = item["name"].template get<std::string>();
			mod_conf->version = item["version"].template get<std::string>();
			dest_array.push_back(mod_conf);
		}
	}
}

bool ModManager::CheckModValidity(const std::string& name, const std::string& version, int required_version) {

	//Check if mod name already exists in list
	for (const auto& loaded_mod : mod_list) {
		if (loaded_mod->name == name) {
			log_line("Mod %s has already been loaded.", name.c_str());
			return false;
		}
	}
	for (const auto& c_mod : c_mod_list) {
		if (name == c_mod.info.name) {
			log_line("Mod %s has already been loaded.", name.c_str());
			return false;
		}
	}

	//Match mod loader version
	if (required_version > VERSION) {
		log_line("Missmatched version between loader (%d) and %s required version (%d) Please update the loader to run this mod.", VERSION, name.c_str(), required_version);
		return false;
	}

	//Check for allowed
	if (allowed.size() > 0) {
		bool is_in = false;
		for (const auto &mod_entry : allowed) {
			if (mod_entry->name == name) {
				is_in = true;

				if (mod_entry->version != version && mod_entry->version != "any") {
					log_line("Missmatched mod version in allowed list for mod %s only version %s is allowed. But found %s", name.c_str(), mod_entry->version.c_str(), version.c_str());
					return false;
				}

				break;
			}
		}

		if (!is_in) {
			log_line("Allowed mod list set but mod %s isn't in it.", name.c_str());
			return false;
		}
	}

	return true;
}

void ModManager::CheckRequired() {
	
	if (required.size() <= 0) return;
	if (mod_list.size() + c_mod_list.size() < required.size()) {
		std::string str = "Required list has more mods than loaded mod list. Terminating...";
		MessageBoxA(NULL, str.c_str(), "Required list error", MB_ICONWARNING | MB_OK);
		Sleep(100);
		TerminateProcess(GetCurrentProcess(), 0);
	}
	//Generate a set of all loaded mod names
	std::unordered_set<std::string> set;
	std::map<std::string, std::string> mod_list_version_lookup;

	for (const auto& mod : mod_list) {
		set.insert(mod->name);
		mod_list_version_lookup.insert({ mod->name, mod->version });
	}
	for (const auto& c_mod : c_mod_list) {
		set.insert(c_mod.info.name);
		mod_list_version_lookup.insert({ c_mod.info.name, c_mod.info.version });
	}

	for (const auto& required_mod : required) {

		if (set.find(required_mod->name) == set.end()) {
			std::string str = "Required mod : " + required_mod->name + " isn't loaded. Terminating...";
			MessageBoxA(NULL, str.c_str(), "Required list error", MB_ICONWARNING | MB_OK);
			Sleep(100);
			TerminateProcess(GetCurrentProcess(), 0);
		}

		if (required_mod->version != "any" && mod_list_version_lookup[required_mod->name] != required_mod->version) {
			std::string str = "Version mismatch for required mod : " + required_mod->name + " version " + required_mod->version + " needed.";
			MessageBoxA(NULL, str.c_str(), "Required list error", MB_ICONWARNING | MB_OK);
			Sleep(100);
			TerminateProcess(GetCurrentProcess(), 0);
		}

	}

}

