#include <Windows.h>
#include <stdlib.h>
#include <iostream>
#include <fstream>
#include <tchar.h>

#include "imgui_injection.h"
#include "ModManager.h"
#include "globals.h"
#include "color.hpp"
#include "log.h"
#include "crash.h"

HANDLE loader_thread;

void SetMhfDllAddy() {
    while (true) {
        HMODULE hge = GetModuleHandleA(HGE_ANCHORS.dll_name);
        if (hge) {
            mhfdll_addy = (int)hge;
            anchors = &HGE_ANCHORS;
            loader_api.edition = PAX_HGE;
            loader_api.game_base = mhfdll_addy;
            return;
        }

        HMODULE lge = GetModuleHandleA(LGE_ANCHORS.dll_name);
        if (lge) {
            mhfdll_addy = (int)lge;
            anchors = &LGE_ANCHORS;
            loader_api.edition = PAX_LGE;
            loader_api.game_base = mhfdll_addy;
            return;
        }

        Sleep(50);
    }
}

DWORD WINAPI Loader(HMODULE base) {

    //Version.dll injects on launcher startup, so we're setting the thread in an infinite loop until the actual game is launched
    SetMhfDllAddy();

    //Creating debug console
    AllocConsole();
    FILE* fp;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    log_open();

    log_line("%s address found: 0x%X", anchors->dll_name, mhfdll_addy);
    crash_install();

    log_line("Loading mod files to loader...");
    ModManager::GetInstance();
    log_line("Done with mod loading...");

    do {
        Sleep(50);
    } while (*(DWORD*)OffsetByDll(anchors->d3d_device) == 0);

    log_line("Beginning of ImGui Setup...");
    IMGuiInjection::hookEndScene();

    //Infinite loop to keep this thread up
    while (true) {
        Sleep(50);
    }
    return 0;
}

BOOL APIENTRY DllMain( HMODULE hModule,
                       DWORD  ul_reason_for_call,
                       LPVOID lpReserved
                     )
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        loader_thread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)Loader, NULL, 0, NULL);
        break;
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }
    return TRUE;
}

