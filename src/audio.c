#include "audio.h"
#include <string.h>

#define KG_CLSCTX_ALL           0x17UL
#define KG_COINIT_MULTITHREADED 0x0UL
#define KG_ERENDER              0
#define KG_ECONSOLE             0
#define KG_RPC_E_CHANGED_MODE   ((HRESULT)0x80010106L)

typedef HRESULT (WINAPI *PFN_COINITEX)(LPVOID, DWORD);
typedef void    (WINAPI *PFN_COUNINIT)(void);
typedef HRESULT (WINAPI *PFN_COCREATE)(const GUID *, void *, DWORD, const GUID *, void **);

typedef struct KG_IAudioMeterInformation KG_IAudioMeterInformation;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(KG_IAudioMeterInformation *This, const GUID *riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(KG_IAudioMeterInformation *This);
    ULONG   (STDMETHODCALLTYPE *Release)(KG_IAudioMeterInformation *This);
    HRESULT (STDMETHODCALLTYPE *GetPeakValue)(KG_IAudioMeterInformation *This, float *pfPeak);
} KG_IAudioMeterInformationVtbl;

struct KG_IAudioMeterInformation {
    const KG_IAudioMeterInformationVtbl *lpVtbl;
};

typedef struct KG_IMMDevice KG_IMMDevice;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(KG_IMMDevice *This, const GUID *riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(KG_IMMDevice *This);
    ULONG   (STDMETHODCALLTYPE *Release)(KG_IMMDevice *This);
    HRESULT (STDMETHODCALLTYPE *Activate)(KG_IMMDevice *This, const GUID *iid, DWORD dwClsCtx, void *pParams, void **ppInterface);
} KG_IMMDeviceVtbl;

struct KG_IMMDevice {
    const KG_IMMDeviceVtbl *lpVtbl;
};

typedef struct KG_IMMDeviceEnumerator KG_IMMDeviceEnumerator;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(KG_IMMDeviceEnumerator *This, const GUID *riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(KG_IMMDeviceEnumerator *This);
    ULONG   (STDMETHODCALLTYPE *Release)(KG_IMMDeviceEnumerator *This);
    HRESULT (STDMETHODCALLTYPE *EnumAudioEndpoints)(KG_IMMDeviceEnumerator *This, int dataFlow, DWORD dwStateMask, void **ppDevices);
    HRESULT (STDMETHODCALLTYPE *GetDefaultAudioEndpoint)(KG_IMMDeviceEnumerator *This, int dataFlow, int role, KG_IMMDevice **ppEndpoint);
} KG_IMMDeviceEnumeratorVtbl;

struct KG_IMMDeviceEnumerator {
    const KG_IMMDeviceEnumeratorVtbl *lpVtbl;
};

static const GUID KG_CLSID_MMDeviceEnumerator = {
    0xbcde0395UL, 0xe52f, 0x467c,
    { 0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e }
};

static const GUID KG_IID_IMMDeviceEnumerator = {
    0xa95664d2UL, 0x9614, 0x4f35,
    { 0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6 }
};

static const GUID KG_IID_IAudioMeterInformation = {
    0xc02216f6UL, 0x8c67, 0x4b5b,
    { 0x9d, 0x00, 0xd0, 0x08, 0xe7, 0x3e, 0x00, 0x64 }
};

static HMODULE                   g_ole32        = NULL;
static PFN_COINITEX              g_co_init_ex   = NULL;
static PFN_COUNINIT              g_co_uninit    = NULL;
static PFN_COCREATE              g_co_create    = NULL;
static int                       g_com_inited   = 0;
static int                       g_audio_ready  = 0;
static KG_IMMDeviceEnumerator   *g_enumerator   = NULL;
static KG_IAudioMeterInformation *g_meter       = NULL;
static DWORD                     g_last_retry   = 0;
static DWORD                     g_silent_since = 0;

static void release_meter(void) {
    if (g_meter) {
        g_meter->lpVtbl->Release(g_meter);
        g_meter = NULL;
    }
}

static int acquire_default_meter(void) {
    KG_IMMDevice *dev = NULL;
    void *meter_ptr = NULL;
    HRESULT hr;

    release_meter();
    if (!g_enumerator) {
        return 0;
    }

    hr = g_enumerator->lpVtbl->GetDefaultAudioEndpoint(
        g_enumerator, KG_ERENDER, KG_ECONSOLE, &dev
    );
    if (FAILED(hr) || !dev) {
        return 0;
    }

    hr = dev->lpVtbl->Activate(
        dev, &KG_IID_IAudioMeterInformation, KG_CLSCTX_ALL, NULL, &meter_ptr
    );
    dev->lpVtbl->Release(dev);

    if (FAILED(hr) || !meter_ptr) {
        return 0;
    }

    g_meter = (KG_IAudioMeterInformation *)meter_ptr;
    return 1;
}

int audio_is_supported(void) {
    DWORD ver = GetVersion();
    BYTE major = LOBYTE(LOWORD(ver));
    return (major >= 6) ? 1 : 0;
}

int audio_init(void) {
    FARPROC fp;
    HRESULT hr;
    void *enum_ptr = NULL;

    if (g_audio_ready) {
        return 1;
    }
    if (!audio_is_supported()) {
        return 0;
    }

    g_ole32 = LoadLibraryW(L"ole32.dll");
    if (!g_ole32) {
        return 0;
    }

    fp = GetProcAddress(g_ole32, "CoInitializeEx");
    if (fp) memcpy(&g_co_init_ex, &fp, sizeof(g_co_init_ex));

    fp = GetProcAddress(g_ole32, "CoUninitialize");
    if (fp) memcpy(&g_co_uninit, &fp, sizeof(g_co_uninit));

    fp = GetProcAddress(g_ole32, "CoCreateInstance");
    if (fp) memcpy(&g_co_create, &fp, sizeof(g_co_create));

    if (!g_co_init_ex || !g_co_uninit || !g_co_create) {
        audio_shutdown();
        return 0;
    }

    hr = g_co_init_ex(NULL, KG_COINIT_MULTITHREADED);
    if (SUCCEEDED(hr)) {
        g_com_inited = 1;
    } else if (hr != KG_RPC_E_CHANGED_MODE) {
        audio_shutdown();
        return 0;
    }

    hr = g_co_create(
        &KG_CLSID_MMDeviceEnumerator, NULL, KG_CLSCTX_ALL,
        &KG_IID_IMMDeviceEnumerator, &enum_ptr
    );
    if (FAILED(hr) || !enum_ptr) {
        audio_shutdown();
        return 0;
    }

    g_enumerator   = (KG_IMMDeviceEnumerator *)enum_ptr;
    g_last_retry   = GetTickCount();
    g_silent_since = g_last_retry;
    acquire_default_meter();

    g_audio_ready = 1;
    return 1;
}

void audio_shutdown(void) {
    release_meter();
    if (g_enumerator) {
        g_enumerator->lpVtbl->Release(g_enumerator);
        g_enumerator = NULL;
    }
    if (g_com_inited && g_co_uninit) {
        g_co_uninit();
    }
    g_com_inited  = 0;
    g_audio_ready = 0;
    g_co_init_ex  = NULL;
    g_co_uninit   = NULL;
    g_co_create   = NULL;
    if (g_ole32) {
        FreeLibrary(g_ole32);
        g_ole32 = NULL;
    }
}

int audio_get_peak(float *out_peak) {
    DWORD now;
    float peak = 0.0f;
    HRESULT hr;

    if (!out_peak) {
        return 0;
    }
    *out_peak = 0.0f;

    if (!g_audio_ready) {
        return 0;
    }

    now = GetTickCount();
    if (!g_meter) {
        if ((DWORD)(now - g_last_retry) >= 1500UL) {
            g_last_retry = now;
            if (!acquire_default_meter()) {
                return 0;
            }
        } else {
            return 0;
        }
    }

    hr = g_meter->lpVtbl->GetPeakValue(g_meter, &peak);
    if (FAILED(hr)) {
        release_meter();
        g_last_retry = now;
        return 0;
    }

    if (peak < 0.0f) peak = 0.0f;
    if (peak > 1.0f) peak = 1.0f;

    if (peak > 0.0001f) {
        g_silent_since = now;
    } else if ((DWORD)(now - g_silent_since) >= 3500UL) {
        g_silent_since = now;
        acquire_default_meter();
    }

    *out_peak = peak;
    return 1;
}