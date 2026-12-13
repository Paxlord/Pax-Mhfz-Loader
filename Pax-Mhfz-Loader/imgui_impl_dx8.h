#pragma once
#include "imgui/imgui.h"
#include "d3d8_types.h"

void ImGui_ImplDX8_Init(IDirect3DDevice8* device);
void ImGui_ImplDX8_NewFrame();
void ImGui_ImplDX8_RenderDrawData(ImDrawData* draw_data);
void ImGui_ImplDX8_InvalidateDeviceObjects();
