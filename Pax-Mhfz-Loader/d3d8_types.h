#pragma once
#include <Windows.h>
#include <d3d9types.h>

enum {
	D3D8TSS_MAGFILTER = 16,
	D3D8TSS_MINFILTER = 17,
};

struct D3DVIEWPORT8 {
	DWORD X;
	DWORD Y;
	DWORD Width;
	DWORD Height;
	float MinZ;
	float MaxZ;
};

struct IDirect3DDevice8;
struct IDirect3DTexture8;
struct IDirect3DVertexBuffer8;
struct IDirect3DIndexBuffer8;

struct IDirect3DResource8_VT {
	void* QueryInterface;
	ULONG(__stdcall* AddRef)(void* self);
	ULONG(__stdcall* Release)(void* self);
	void* GetDevice;
	void* SetPrivateData;
	void* GetPrivateData;
	void* FreePrivateData;
	void* SetPriority;
	void* GetPriority;
	void* PreLoad;
	void* GetType;
};

struct IDirect3DVertexBuffer8_VT : IDirect3DResource8_VT {
	HRESULT(__stdcall* Lock)(IDirect3DVertexBuffer8* self, UINT offset, UINT size, BYTE** data, DWORD flags);
	HRESULT(__stdcall* Unlock)(IDirect3DVertexBuffer8* self);
	void* GetDesc;
};

struct IDirect3DIndexBuffer8_VT : IDirect3DResource8_VT {
	HRESULT(__stdcall* Lock)(IDirect3DIndexBuffer8* self, UINT offset, UINT size, BYTE** data, DWORD flags);
	HRESULT(__stdcall* Unlock)(IDirect3DIndexBuffer8* self);
	void* GetDesc;
};

struct IDirect3DTexture8_VT : IDirect3DResource8_VT {
	void* SetLOD;
	void* GetLOD;
	void* GetLevelCount;
	void* GetLevelDesc;
	void* GetSurfaceLevel;
	HRESULT(__stdcall* LockRect)(IDirect3DTexture8* self, UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags);
	HRESULT(__stdcall* UnlockRect)(IDirect3DTexture8* self, UINT level);
	void* AddDirtyRect;
};

struct IDirect3DVertexBuffer8 { IDirect3DVertexBuffer8_VT* vt; };
struct IDirect3DIndexBuffer8 { IDirect3DIndexBuffer8_VT* vt; };
struct IDirect3DTexture8 { IDirect3DTexture8_VT* vt; };

struct IDirect3DDevice8_VT {
	void* QueryInterface;
	ULONG(__stdcall* AddRef)(IDirect3DDevice8* self);
	ULONG(__stdcall* Release)(IDirect3DDevice8* self);
	void* TestCooperativeLevel;
	void* GetAvailableTextureMem;
	void* ResourceManagerDiscardBytes;
	void* GetDirect3D;
	void* GetDeviceCaps;
	void* GetDisplayMode;
	void* GetCreationParameters;
	void* SetCursorProperties;
	void* SetCursorPosition;
	void* ShowCursor;
	void* CreateAdditionalSwapChain;
	void* Reset;
	void* Present;
	void* GetBackBuffer;
	void* GetRasterStatus;
	void* SetGammaRamp;
	void* GetGammaRamp;
	HRESULT(__stdcall* CreateTexture)(IDirect3DDevice8* self, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture8** texture);
	void* CreateVolumeTexture;
	void* CreateCubeTexture;
	HRESULT(__stdcall* CreateVertexBuffer)(IDirect3DDevice8* self, UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer8** buffer);
	HRESULT(__stdcall* CreateIndexBuffer)(IDirect3DDevice8* self, UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer8** buffer);
	void* CreateRenderTarget;
	void* CreateDepthStencilSurface;
	void* CreateImageSurface;
	void* CopyRects;
	void* UpdateTexture;
	void* GetFrontBuffer;
	void* SetRenderTarget;
	void* GetRenderTarget;
	void* GetDepthStencilSurface;
	void* BeginScene;
	void* EndScene;
	void* Clear;
	HRESULT(__stdcall* SetTransform)(IDirect3DDevice8* self, D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix);
	HRESULT(__stdcall* GetTransform)(IDirect3DDevice8* self, D3DTRANSFORMSTATETYPE state, D3DMATRIX* matrix);
	void* MultiplyTransform;
	HRESULT(__stdcall* SetViewport)(IDirect3DDevice8* self, const D3DVIEWPORT8* viewport);
	void* GetViewport;
	void* SetMaterial;
	void* GetMaterial;
	void* SetLight;
	void* GetLight;
	void* LightEnable;
	void* GetLightEnable;
	void* SetClipPlane;
	void* GetClipPlane;
	HRESULT(__stdcall* SetRenderState)(IDirect3DDevice8* self, D3DRENDERSTATETYPE state, DWORD value);
	void* GetRenderState;
	void* BeginStateBlock;
	void* EndStateBlock;
	HRESULT(__stdcall* ApplyStateBlock)(IDirect3DDevice8* self, DWORD token);
	void* CaptureStateBlock;
	HRESULT(__stdcall* DeleteStateBlock)(IDirect3DDevice8* self, DWORD token);
	HRESULT(__stdcall* CreateStateBlock)(IDirect3DDevice8* self, D3DSTATEBLOCKTYPE type, DWORD* token);
	void* SetClipStatus;
	void* GetClipStatus;
	void* GetTexture;
	HRESULT(__stdcall* SetTexture)(IDirect3DDevice8* self, DWORD stage, void* texture);
	void* GetTextureStageState;
	HRESULT(__stdcall* SetTextureStageState)(IDirect3DDevice8* self, DWORD stage, DWORD type, DWORD value);
	void* ValidateDevice;
	void* GetInfo;
	void* SetPaletteEntries;
	void* GetPaletteEntries;
	void* SetCurrentTexturePalette;
	void* GetCurrentTexturePalette;
	void* DrawPrimitive;
	HRESULT(__stdcall* DrawIndexedPrimitive)(IDirect3DDevice8* self, D3DPRIMITIVETYPE type, UINT min_index, UINT vertex_count, UINT start_index, UINT primitive_count);
	void* DrawPrimitiveUP;
	void* DrawIndexedPrimitiveUP;
	void* ProcessVertices;
	void* CreateVertexShader;
	HRESULT(__stdcall* SetVertexShader)(IDirect3DDevice8* self, DWORD handle);
	void* GetVertexShader;
	void* DeleteVertexShader;
	void* SetVertexShaderConstant;
	void* GetVertexShaderConstant;
	void* GetVertexShaderDeclaration;
	void* GetVertexShaderFunction;
	HRESULT(__stdcall* SetStreamSource)(IDirect3DDevice8* self, UINT stream, IDirect3DVertexBuffer8* buffer, UINT stride);
	void* GetStreamSource;
	HRESULT(__stdcall* SetIndices)(IDirect3DDevice8* self, IDirect3DIndexBuffer8* buffer, UINT base_vertex);
	void* GetIndices;
	void* CreatePixelShader;
	HRESULT(__stdcall* SetPixelShader)(IDirect3DDevice8* self, DWORD handle);
	void* GetPixelShader;
	void* DeletePixelShader;
	void* SetPixelShaderConstant;
	void* GetPixelShaderConstant;
	void* GetPixelShaderFunction;
	void* DrawRectPatch;
	void* DrawTriPatch;
	void* DeletePatch;
};

struct IDirect3DDevice8 { IDirect3DDevice8_VT* vt; };
