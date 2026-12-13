#include "imgui_impl_dx8.h"

struct Dx8Vertex {
	float pos[3];
	D3DCOLOR col;
	float uv[2];
};

static const DWORD DX8_FVF = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;

static IDirect3DDevice8* dx8_device;
static IDirect3DVertexBuffer8* dx8_vb;
static IDirect3DIndexBuffer8* dx8_ib;
static IDirect3DTexture8* dx8_font;
static int dx8_vb_size = 5000;
static int dx8_ib_size = 10000;

static D3DCOLOR dx8_argb(ImU32 col) {
	return (col & 0xFF00FF00) | ((col & 0xFF0000) >> 16) | ((col & 0xFF) << 16);
}

static void dx8_set_clip(float left, float top, float right, float bottom, ImVec2 display_pos) {
	D3DVIEWPORT8 vp = { (DWORD)left, (DWORD)top, (DWORD)(right - left), (DWORD)(bottom - top), 0.0f, 1.0f };
	dx8_device->vt->SetViewport(dx8_device, &vp);

	float L = left + display_pos.x + 0.5f;
	float R = right + display_pos.x + 0.5f;
	float T = top + display_pos.y + 0.5f;
	float B = bottom + display_pos.y + 0.5f;
	D3DMATRIX projection = { { {
		2.0f / (R - L), 0.0f, 0.0f, 0.0f,
		0.0f, 2.0f / (T - B), 0.0f, 0.0f,
		0.0f, 0.0f, 0.5f, 0.0f,
		(L + R) / (L - R), (T + B) / (B - T), 0.5f, 1.0f
	} } };
	dx8_device->vt->SetTransform(dx8_device, D3DTS_PROJECTION, &projection);
}

static void dx8_setup_render_state(ImDrawData* draw_data) {
	IDirect3DDevice8_VT* vt = dx8_device->vt;
	vt->SetPixelShader(dx8_device, 0);
	vt->SetVertexShader(dx8_device, DX8_FVF);
	vt->SetRenderState(dx8_device, D3DRS_FILLMODE, D3DFILL_SOLID);
	vt->SetRenderState(dx8_device, D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
	vt->SetRenderState(dx8_device, D3DRS_ZWRITEENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_ALPHATESTENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_CULLMODE, D3DCULL_NONE);
	vt->SetRenderState(dx8_device, D3DRS_ZENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_ALPHABLENDENABLE, TRUE);
	vt->SetRenderState(dx8_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	vt->SetRenderState(dx8_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	vt->SetRenderState(dx8_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	vt->SetRenderState(dx8_device, D3DRS_FOGENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_RANGEFOGENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_SPECULARENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_STENCILENABLE, FALSE);
	vt->SetRenderState(dx8_device, D3DRS_CLIPPING, TRUE);
	vt->SetRenderState(dx8_device, D3DRS_LIGHTING, FALSE);
	vt->SetTextureStageState(dx8_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	vt->SetTextureStageState(dx8_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	vt->SetTextureStageState(dx8_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	vt->SetTextureStageState(dx8_device, 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	vt->SetTextureStageState(dx8_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	vt->SetTextureStageState(dx8_device, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	vt->SetTextureStageState(dx8_device, 0, D3D8TSS_MINFILTER, D3DTEXF_LINEAR);
	vt->SetTextureStageState(dx8_device, 0, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR);
	vt->SetTextureStageState(dx8_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	vt->SetTextureStageState(dx8_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

	D3DMATRIX identity = { { { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f } } };
	vt->SetTransform(dx8_device, D3DTS_WORLD, &identity);
	vt->SetTransform(dx8_device, D3DTS_VIEW, &identity);
	dx8_set_clip(0.0f, 0.0f, draw_data->DisplaySize.x, draw_data->DisplaySize.y, draw_data->DisplayPos);
}

static void dx8_create_font_texture() {
	ImGuiIO& io = ImGui::GetIO();
	unsigned char* pixels;
	int width, height;
	io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

	dx8_device->vt->CreateTexture(dx8_device, width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &dx8_font);
	D3DLOCKED_RECT locked;
	dx8_font->vt->LockRect(dx8_font, 0, &locked, nullptr, 0);
	for (int y = 0; y < height; y++) {
		ImU32* src = (ImU32*)(pixels + (size_t)width * 4 * y);
		D3DCOLOR* dst = (D3DCOLOR*)((unsigned char*)locked.pBits + (size_t)locked.Pitch * y);
		for (int x = 0; x < width; x++)
			dst[x] = dx8_argb(src[x]);
	}
	dx8_font->vt->UnlockRect(dx8_font, 0);
	io.Fonts->SetTexID((ImTextureID)dx8_font);
}

void ImGui_ImplDX8_Init(IDirect3DDevice8* device) {
	ImGuiIO& io = ImGui::GetIO();
	io.BackendRendererName = "imgui_impl_dx8";
	io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
	dx8_device = device;
	dx8_device->vt->AddRef(dx8_device);
}

void ImGui_ImplDX8_NewFrame() {
	if (!dx8_font)
		dx8_create_font_texture();
}

void ImGui_ImplDX8_InvalidateDeviceObjects() {
	if (dx8_vb) { dx8_vb->vt->Release(dx8_vb); dx8_vb = nullptr; }
	if (dx8_ib) { dx8_ib->vt->Release(dx8_ib); dx8_ib = nullptr; }
}

void ImGui_ImplDX8_RenderDrawData(ImDrawData* draw_data) {
	if (draw_data->DisplaySize.x <= 0.0f || draw_data->DisplaySize.y <= 0.0f)
		return;

	IDirect3DDevice8_VT* vt = dx8_device->vt;

	if (!dx8_vb || dx8_vb_size < draw_data->TotalVtxCount) {
		if (dx8_vb) { dx8_vb->vt->Release(dx8_vb); dx8_vb = nullptr; }
		dx8_vb_size = draw_data->TotalVtxCount + 5000;
		if (vt->CreateVertexBuffer(dx8_device, dx8_vb_size * sizeof(Dx8Vertex), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, DX8_FVF, D3DPOOL_DEFAULT, &dx8_vb) < 0)
			return;
	}
	if (!dx8_ib || dx8_ib_size < draw_data->TotalIdxCount) {
		if (dx8_ib) { dx8_ib->vt->Release(dx8_ib); dx8_ib = nullptr; }
		dx8_ib_size = draw_data->TotalIdxCount + 10000;
		if (vt->CreateIndexBuffer(dx8_device, dx8_ib_size * sizeof(ImDrawIdx), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, sizeof(ImDrawIdx) == 2 ? D3DFMT_INDEX16 : D3DFMT_INDEX32, D3DPOOL_DEFAULT, &dx8_ib) < 0)
			return;
	}

	DWORD state_block;
	if (vt->CreateStateBlock(dx8_device, D3DSBT_ALL, &state_block) < 0)
		return;

	D3DMATRIX last_world, last_view, last_projection;
	vt->GetTransform(dx8_device, D3DTS_WORLD, &last_world);
	vt->GetTransform(dx8_device, D3DTS_VIEW, &last_view);
	vt->GetTransform(dx8_device, D3DTS_PROJECTION, &last_projection);

	Dx8Vertex* vtx_dst;
	ImDrawIdx* idx_dst;
	dx8_vb->vt->Lock(dx8_vb, 0, (UINT)(draw_data->TotalVtxCount * sizeof(Dx8Vertex)), (BYTE**)&vtx_dst, D3DLOCK_DISCARD);
	dx8_ib->vt->Lock(dx8_ib, 0, (UINT)(draw_data->TotalIdxCount * sizeof(ImDrawIdx)), (BYTE**)&idx_dst, D3DLOCK_DISCARD);
	for (int n = 0; n < draw_data->CmdListsCount; n++) {
		const ImDrawList* cmd_list = draw_data->CmdLists[n];
		const ImDrawVert* vtx_src = cmd_list->VtxBuffer.Data;
		for (int i = 0; i < cmd_list->VtxBuffer.Size; i++) {
			vtx_dst->pos[0] = vtx_src->pos.x;
			vtx_dst->pos[1] = vtx_src->pos.y;
			vtx_dst->pos[2] = 0.0f;
			vtx_dst->col = dx8_argb(vtx_src->col);
			vtx_dst->uv[0] = vtx_src->uv.x;
			vtx_dst->uv[1] = vtx_src->uv.y;
			vtx_dst++;
			vtx_src++;
		}
		memcpy(idx_dst, cmd_list->IdxBuffer.Data, cmd_list->IdxBuffer.Size * sizeof(ImDrawIdx));
		idx_dst += cmd_list->IdxBuffer.Size;
	}
	dx8_vb->vt->Unlock(dx8_vb);
	dx8_ib->vt->Unlock(dx8_ib);
	vt->SetStreamSource(dx8_device, 0, dx8_vb, sizeof(Dx8Vertex));

	dx8_setup_render_state(draw_data);

	ImVec2 clip_off = draw_data->DisplayPos;
	ImVec2 display = draw_data->DisplaySize;
	int global_vtx_offset = 0;
	int global_idx_offset = 0;
	for (int n = 0; n < draw_data->CmdListsCount; n++) {
		const ImDrawList* cmd_list = draw_data->CmdLists[n];
		for (int cmd_i = 0; cmd_i < cmd_list->CmdBuffer.Size; cmd_i++) {
			const ImDrawCmd* pcmd = &cmd_list->CmdBuffer[cmd_i];
			if (pcmd->UserCallback) {
				if (pcmd->UserCallback == ImDrawCallback_ResetRenderState)
					dx8_setup_render_state(draw_data);
				else
					pcmd->UserCallback(cmd_list, pcmd);
				continue;
			}

			float left = pcmd->ClipRect.x - clip_off.x;
			float top = pcmd->ClipRect.y - clip_off.y;
			float right = pcmd->ClipRect.z - clip_off.x;
			float bottom = pcmd->ClipRect.w - clip_off.y;
			if (left < 0.0f) left = 0.0f;
			if (top < 0.0f) top = 0.0f;
			if (right > display.x) right = display.x;
			if (bottom > display.y) bottom = display.y;
			if (right <= left || bottom <= top)
				continue;

			dx8_set_clip(left, top, right, bottom, clip_off);
			vt->SetTexture(dx8_device, 0, pcmd->GetTexID());
			vt->SetIndices(dx8_device, dx8_ib, pcmd->VtxOffset + global_vtx_offset);
			vt->DrawIndexedPrimitive(dx8_device, D3DPT_TRIANGLELIST, 0, (UINT)cmd_list->VtxBuffer.Size, pcmd->IdxOffset + global_idx_offset, pcmd->ElemCount / 3);
		}
		global_idx_offset += cmd_list->IdxBuffer.Size;
		global_vtx_offset += cmd_list->VtxBuffer.Size;
	}

	vt->SetTransform(dx8_device, D3DTS_WORLD, &last_world);
	vt->SetTransform(dx8_device, D3DTS_VIEW, &last_view);
	vt->SetTransform(dx8_device, D3DTS_PROJECTION, &last_projection);
	vt->ApplyStateBlock(dx8_device, state_block);
	vt->DeleteStateBlock(dx8_device, state_block);
}
