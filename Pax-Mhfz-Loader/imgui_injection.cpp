#include "imgui_injection.h"
#include <fstream>
#include <ini.h>
#include "color.hpp"
#include "crash.h"
#include "d3d8_types.h"
#include <iterator>

typedef HRESULT(__stdcall* EndScene)(IDirect3DDevice9* pDevice);
typedef HRESULT(APIENTRY* Reset)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
EndScene pEndScene;
Reset oReset;

WNDPROC oWndProc;
HWND window;
CRITICAL_SECTION imgui_lock;

LPDIRECT3DDEVICE9 game_pDevice;

bool init = false;
bool showMenu = true;
bool f12_was_down = false;

void InitImGUI(LPDIRECT3DDEVICE9 lpDevice) {
    ImGui::CreateContext();

    ModManager::GetInstance()->InitializeImGUI(ImGui::GetCurrentContext());
    game_pDevice = lpDevice;
    ModManager::GetInstance()->OnInitImGUIAll();

    ImGuiIO& io = ImGui::GetIO();
    //io.ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX9_Init(lpDevice);
    io.ImeWindowHandle = window;

    mINI::INIFile imgui("./paxloader.ini");
    mINI::INIStructure ini_imgui;

    imgui.read(ini_imgui);

    auto dont_show_val = ini_imgui.get("Mod Menu Config").get("dont_show");
    if(!dont_show_val.empty())
        showMenu = !(std::stoi(dont_show_val) != 0);
}


HRESULT __stdcall hkEndScene(IDirect3DDevice9* pDevice) {
    
    if (!init) {
        if (*(DWORD*)OffsetByDll(anchors->stage_struct) == 0)
            return pEndScene(pDevice);

        crash_note_game_thread();
        log_line("Attaching all mods...");
        ModManager::GetInstance()->AttachAll();
        ModManager::GetInstance()->HookUpdates();
        EnterCriticalSection(&imgui_lock);
        InitImGUI(pDevice);
        LeaveCriticalSection(&imgui_lock);
        init = true;
    }

    EnterCriticalSection(&imgui_lock);
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    
    bool f12_down = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
    if (f12_down && !f12_was_down && GetForegroundWindow() == window)
        showMenu = !showMenu;
    f12_was_down = f12_down;

    ImGui::GetIO().MouseDrawCursor = showMenu;
    if (showMenu == true && mhfdll_addy) {
        ModManager::GetInstance()->DrawModMenu();
    }

    if (mhfdll_addy) {
        ModManager::GetInstance()->DrawOverlay(showMenu);
    }
    
    ImGui::EndFrame();
    ImGui::Render();
    ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
    LeaveCriticalSection(&imgui_lock);

    return pEndScene(pDevice);
}

HRESULT APIENTRY hkReset(IDirect3DDevice9* pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
    ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = oReset(pDevice, pPresentationParameters);
    ImGui_ImplDX9_CreateDeviceObjects();
    return hr;
}

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (showMenu) {
        EnterCriticalSection(&imgui_lock);
        LRESULT handled = ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);
        LeaveCriticalSection(&imgui_lock);
        if (handled)
            return true;
    }
    return CallWindowProc(oWndProc, hwnd, msg, wParam, lParam);
}

void IMGuiInjection::hookEndScene() {
    log_line("Starting DX9 Hooking process...");
    InitializeCriticalSection(&imgui_lock);
    window = *(HWND*)OffsetByDll(anchors->hwnd);
    IDirect3DDevice9* pDevice = *(IDirect3DDevice9**)OffsetByDll(anchors->d3d_device);
    log_line("Game window 0x%X, game device 0x%X", (DWORD)window, (DWORD)pDevice);

    void** vTable = *reinterpret_cast<void***>(pDevice);

    if (MH_Initialize() != MH_OK) {
        log_line("Failed to initialize MinHook");
        return;
    }

    if (MH_CreateHook(vTable[42], &hkEndScene, reinterpret_cast<void**>(&pEndScene)) != MH_OK) {
        log_line("Failed to create hook");
        return;
    }

    if (MH_EnableHook(vTable[42]) != MH_OK) {
        log_line("Failed to enable hook");
        return;
    }
    log_line("Hooked EndScene...");

    MH_CreateHook(vTable[16], &hkReset, reinterpret_cast<void**>(&oReset));
    MH_EnableHook(vTable[16]);

    log_line("Hooked Reset...");

    log_line("Imgui Injection complete!");
    oWndProc = (WNDPROC)SetWindowLongPtr(window, GWL_WNDPROC, (LONG_PTR)WndProc);
}

typedef HRESULT(WINAPI* t_D3DXCreateTextureFromFileA)(IDirect3DDevice9* device, LPCSTR path, IDirect3DTexture9** texture);

void* IMGuiInjection::CreateDx9Tex(std::string tex_path) {
    t_D3DXCreateTextureFromFileA D3DXCreateTextureFromFileA = (t_D3DXCreateTextureFromFileA)GetProcAddress(GetModuleHandleA("d3dx9_43.dll"), "D3DXCreateTextureFromFileA");
    PDIRECT3DTEXTURE9 pTexture = NULL;
    log_line("Creating dx9 texture pointer from file : %s", tex_path.c_str());
    HRESULT hr = D3DXCreateTextureFromFileA(game_pDevice, tex_path.c_str(), &pTexture);
    if (FAILED(hr)) {
        log_line("Failed to create texture with code %X", hr);
        return NULL;
    }
    return reinterpret_cast<void*>(pTexture);
}

typedef HRESULT(__stdcall* t_D3DXCreateTextureFromFileInMemory)(IDirect3DDevice8* device, const void* data, UINT size, IDirect3DTexture8** texture);

void* IMGuiInjection::CreateDx8Tex(std::string tex_path) {
    t_D3DXCreateTextureFromFileInMemory D3DXCreateTextureFromFileInMemory = (t_D3DXCreateTextureFromFileInMemory)OffsetByDll(0x158AC15);
    log_line("Creating dx8 texture pointer from file : %s", tex_path.c_str());

    std::ifstream file(tex_path, std::ios::binary);
    if (!file) {
        log_line("Failed to open texture file");
        return NULL;
    }
    std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    IDirect3DDevice8* device = *(IDirect3DDevice8**)OffsetByDll(anchors->d3d_device);
    IDirect3DTexture8* texture = NULL;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(device, data.data(), (UINT)data.size(), &texture);
    if (FAILED(hr)) {
        log_line("Failed to create texture with code %X", hr);
        return NULL;
    }
    return reinterpret_cast<void*>(texture);
}
