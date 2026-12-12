#include <xtl.h>
#include <d3d9.h>

static IDirect3D9 *g_d3d = NULL;
static D3DDevice *g_device = NULL;

static bool InitializeVideo()
{
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp, sizeof(pp));
    pp.BackBufferWidth = 1280;
    pp.BackBufferHeight = 720;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.BackBufferCount = 2;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = NULL;
    pp.Windowed = FALSE;
    pp.EnableAutoDepthStencil = TRUE;
    pp.AutoDepthStencilFormat = D3DFMT_D24S8;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_d3d)
        return false;

    /* The Xbox 360 XDK exposes its device as D3DDevice, not the desktop
       IDirect3DDevice9 typedef. */
    if (FAILED(g_d3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL,
        D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp,
        reinterpret_cast<IDirect3DDevice9 **>(&g_device))))
        return false;

    return true;
}

void __cdecl main()
{
    XINPUT_STATE pad;
    DWORD connected = 0;
    bool running = true;

    XInitDevices(0, NULL);
    if (!InitializeVideo())
        for (;;)
            Sleep(1000);

    while (running)
    {
        ZeroMemory(&pad, sizeof(pad));
        if (XInputGetState(0, &pad) == ERROR_SUCCESS)
        {
            if (pad.Gamepad.wButtons & XINPUT_GAMEPAD_BACK)
                running = false;
            connected = 1;
        }
        else
        {
            connected = 0;
        }

        g_device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
            connected ? D3DCOLOR_XRGB(18, 28, 42) : D3DCOLOR_XRGB(42, 18, 28),
            1.0f, 0);
        g_device->BeginScene();
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
    }

    if (g_device)
        g_device->Release();
    if (g_d3d)
        g_d3d->Release();
}
