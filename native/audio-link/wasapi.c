/* SPDX-License-Identifier: MPL-2.0 */
/* A shared WASAPI render client on the exact VB-CABLE endpoint selected
 * in Windows. One connection on one thread. Never use the default device. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mmddk.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

static IAudioClient *audio;
static IAudioRenderClient *render;
static UINT32 capacity, priming;
static int playing, initialized;

__declspec(dllexport) void cable_close(void)
{
    if (playing) IAudioClient_Stop(audio);
    if (render) IAudioRenderClient_Release(render);
    if (audio) IAudioClient_Release(audio);
    if (initialized) CoUninitialize();
    audio = NULL;
    render = NULL;
    playing = initialized = 0;
}

#define CHECK(call) do { hr = (call); if (FAILED(hr)) goto done; } while (0)
__declspec(dllexport) HRESULT cable_open(UINT device, UINT rate, const WCHAR *expected)
{
    if (audio) return E_UNEXPECTED;
    IMMDeviceEnumerator *list = NULL;
    IMMDevice *endpoint = NULL;
    HWAVEOUT index = (HWAVEOUT)(UINT_PTR)device;
    WCHAR id[512];
    DWORD size = 0;
    WAVEOUTCAPSW caps;
    HRESULT hr;
    if (waveOutMessage(index, DRV_QUERYFUNCTIONINSTANCEIDSIZE, (DWORD_PTR)&size, 0) ||
        !size || size > sizeof(id) ||
        waveOutMessage(index, DRV_QUERYFUNCTIONINSTANCEID, (DWORD_PTR)id, size) ||
        waveOutGetDevCapsW(device, &caps, sizeof(caps)) ||
        wcscmp(caps.szPname, expected)) return E_INVALIDARG;

    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return hr;
    initialized = SUCCEEDED(hr);
    CHECK(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER,
                           &IID_IMMDeviceEnumerator, (void **)&list));
    CHECK(IMMDeviceEnumerator_GetDevice(list, id, &endpoint));
    CHECK(IMMDevice_Activate(endpoint, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&audio));
    CHECK(IAudioClient_Initialize(audio, AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        500000, 0, &fmt, NULL)); /* 50 ms ceiling in 100 ns units */
    CHECK(IAudioClient_GetBufferSize(audio, &capacity));
    CHECK(IAudioClient_GetService(audio, &IID_IAudioRenderClient, (void **)&render));
    priming = rate * 18 / 1000;
    if (capacity < priming) hr = E_FAIL;
done:
    if (endpoint) IMMDevice_Release(endpoint);
    if (list) IMMDeviceEnumerator_Release(list);
    if (FAILED(hr)) cable_close();
    return hr;
}

__declspec(dllexport) HRESULT cable_write(const BYTE *pcm, UINT32 frames, UINT32 *queued)
{
    HRESULT hr;
    UINT32 padding;
    BYTE *data;
    if (!render || !frames || frames > capacity) return E_INVALIDARG;
    CHECK(IAudioClient_GetCurrentPadding(audio, &padding));
    int reset = padding + frames > capacity;
    if (reset) {
        if (playing) CHECK(IAudioClient_Stop(audio));
        playing = 0;
        CHECK(IAudioClient_Reset(audio));
        padding = 0;
    }
    CHECK(IAudioRenderClient_GetBuffer(render, frames, &data));
    memcpy(data, pcm, 4u * frames);
    CHECK(IAudioRenderClient_ReleaseBuffer(render, frames, 0));
    *queued = padding + frames;
    if (!playing && *queued >= priming) {
        CHECK(IAudioClient_Start(audio));
        playing = 1;
    }
    return reset ? S_FALSE : S_OK;
done:
    return hr;
}
