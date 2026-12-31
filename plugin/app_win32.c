// drip's own window, sound and keyboards on Windows: WASAPI and the keyboards of winmm.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <mmsystem.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "app.h"

// ---- sound

static HANDLE wake;             // Windows wants more sound
static atomic_bool moved;       // other loudspeakers were picked, or these are gone

static HRESULT STDMETHODCALLTYPE watch_query(IMMNotificationClient *p, REFIID iid, void **out) {
    BOOL mine = IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IMMNotificationClient);
    *out = mine ? p : NULL;
    return mine ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE watch_one(IMMNotificationClient *p) { (void)p; return 1; }
static HRESULT STDMETHODCALLTYPE watch_state(IMMNotificationClient *p, LPCWSTR id, DWORD state) { (void)p, (void)id, (void)state; return S_OK; }
static HRESULT STDMETHODCALLTYPE watch_device(IMMNotificationClient *p, LPCWSTR id) { (void)p, (void)id; return S_OK; }
static HRESULT STDMETHODCALLTYPE watch_default(IMMNotificationClient *p, EDataFlow flow, ERole role, LPCWSTR id) {
    (void)p, (void)id;
    if (flow == eRender && role == eConsole) atomic_store(&moved, true), SetEvent(wake);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE watch_value(IMMNotificationClient *p, LPCWSTR id, const PROPERTYKEY key) { (void)p, (void)id, (void)key; return S_OK; }
static IMMNotificationClientVtbl WATCH = {watch_query, watch_one, watch_one, watch_state, watch_device, watch_device, watch_default, watch_value};
static IMMNotificationClient watch = {&WATCH};

static bool takes_floats(const WAVEFORMATEX *f) {
    if (f->wBitsPerSample != 32) return false;
    if (f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) return true;
    static const GUID FLOATS = {WAVE_FORMAT_IEEE_FLOAT, 0, 0x10, {0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71}};
    return f->wFormatTag == WAVE_FORMAT_EXTENSIBLE && IsEqualGUID(&((const WAVEFORMATEXTENSIBLE *)f)->SubFormat, &FLOATS);
}

// The newer way gets sound out in less time, where the computer can do it.
static HRESULT start_quick(IMMDevice *device, IAudioClient **client, const WAVEFORMATEX *format) {
    IAudioClient3 *quick;
    HRESULT r = IMMDevice_Activate(device, &IID_IAudioClient3, CLSCTX_ALL, NULL, (void **)&quick);
    if (FAILED(r)) return r;
    UINT32 usual, step, least, most;
    r = IAudioClient3_GetSharedModeEnginePeriod(quick, format, &usual, &step, &least, &most);
    if (SUCCEEDED(r)) {
        UINT32 want = format->nSamplesPerSec / 200; // 5 ms
        if (step) want = (want + step - 1) / step * step;
        if (want < least) want = least;
        if (want > most) want = most;
        r = IAudioClient3_InitializeSharedAudioStream(quick, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, want, format, NULL);
    }
    if (FAILED(r)) IAudioClient3_Release(quick);
    else *client = (IAudioClient *)quick; // the new one begins like the old one
    return r;
}

static HRESULT start_usual(IMMDevice *device, IAudioClient **client, const WAVEFORMATEX *format, DWORD flags) {
    HRESULT r = IMMDevice_Activate(device, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)client);
    if (FAILED(r)) return r;
    r = IAudioClient_Initialize(*client, AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | flags, 0, 0, format, NULL);
    if (FAILED(r)) IAudioClient_Release(*client);
    return r;
}

// Plays through the loudspeakers that are picked now, until they change.
static void play_through(IMMDevice *device) {
    IAudioClient *client = NULL;
    IAudioRenderClient *out = NULL;
    WAVEFORMATEX *mix = NULL, plain = {WAVE_FORMAT_IEEE_FLOAT, 2, 48000, 48000 * 8, 8, 32, 0};
    if (FAILED(IMMDevice_Activate(device, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&client))) return;
    HRESULT r = IAudioClient_GetMixFormat(client, &mix);
    IAudioClient_Release(client);
    client = NULL;
    if (FAILED(r)) return;
    int channels = mix->nChannels, rate = (int)mix->nSamplesPerSec;
    if (takes_floats(mix)) {
        r = start_quick(device, &client, mix);
        if (FAILED(r)) r = start_usual(device, &client, mix, 0);
    } else {
        channels = 2, plain.nSamplesPerSec = (DWORD)rate, plain.nAvgBytesPerSec = (DWORD)rate * 8;
        r = start_usual(device, &client, &plain, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY);
    }
    CoTaskMemFree(mix);
    if (FAILED(r)) return;

    UINT32 room = 0, waiting = 0;
    BYTE *to;
    app_rate(rate);
    if (SUCCEEDED(IAudioClient_SetEventHandle(client, wake)) && SUCCEEDED(IAudioClient_GetBufferSize(client, &room)) &&
        SUCCEEDED(IAudioClient_GetService(client, &IID_IAudioRenderClient, (void **)&out))) {
        bool started = false;
        while (!atomic_load(&moved)) {
            if (FAILED(IAudioClient_GetCurrentPadding(client, &waiting))) break;
            UINT32 n = room - waiting;
            if (n) {
                if (FAILED(IAudioRenderClient_GetBuffer(out, n, &to))) break;
                app_sound((float *)to, channels, (int)n);
                IAudioRenderClient_ReleaseBuffer(out, n, 0);
            }
            if (!started && FAILED(IAudioClient_Start(client))) break;
            started = true;
            if (WaitForSingleObject(wake, 1000) != WAIT_OBJECT_0) break; // it has gone quiet
        }
        IAudioClient_Stop(client);
        IAudioRenderClient_Release(out);
    }
    IAudioClient_Release(client);
}

static DWORD WINAPI play(void *nobody) {
    (void)nobody;
    DWORD task = 0;
    IMMDeviceEnumerator *all;
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 1;
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&all))) return 1;
    AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
    IMMDeviceEnumerator_RegisterEndpointNotificationCallback(all, &watch);
    for (;;) {
        IMMDevice *device;
        atomic_store(&moved, false);
        if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(all, eRender, eConsole, &device))) {
            play_through(device);
            IMMDevice_Release(device);
        }
        Sleep(atomic_load(&moved) ? 50 : 500);
    }
}

bool system_sound(void) {
    static HANDLE thread; // it tries again by itself
    if (!wake) wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!thread) thread = CreateThread(NULL, 0, play, NULL, 0, NULL);
    return thread != NULL;
}

// ---- keyboards

static HMIDIIN open_in[APP_INPUTS];

static void CALLBACK hear(HMIDIIN in, UINT kind, DWORD_PTR input, DWORD_PTR message, DWORD_PTR when) {
    (void)in, (void)when;
    if (kind != MIM_DATA) return;
    unsigned char bytes[3] = {(unsigned char)message, (unsigned char)(message >> 8), (unsigned char)(message >> 16)};
    int length = bytes[0] >= 0xF0 ? bytes[0] == 0xF2 ? 3 : bytes[0] == 0xF1 || bytes[0] == 0xF3 ? 2 : 1 : (bytes[0] & 0xE0) == 0xC0 ? 2 : 3;
    app_midi((int)input, bytes, length);
}

int system_inputs(char names[APP_INPUTS][INNER_NAME]) {
    int count = 0;
    for (UINT i = 0, all = midiInGetNumDevs(); i < all && count < APP_INPUTS; i++, count++) {
        MIDIINCAPSW about;
        if (midiInGetDevCapsW(i, &about, sizeof about) != MMSYSERR_NOERROR) about.szPname[0] = 0;
        about.szPname[MAXPNAMELEN - 1] = 0;
        char name[MAXPNAMELEN * 4];
        if (!WideCharToMultiByte(CP_UTF8, 0, about.szPname, -1, name, sizeof name, NULL, NULL) || !*name) strcpy(name, "keyboard");
        snprintf(names[count], INNER_NAME, "%.63s", name);
    }
    return count;
}

bool system_listen(int count, int picked) {
    bool all = true;
    for (int i = 0; i < APP_INPUTS; i++) {
        if (!open_in[i]) continue;
        midiInReset(open_in[i]);
        midiInClose(open_in[i]);
        open_in[i] = NULL;
    }
    for (int i = 0; i < count; i++) {
        if (picked && picked != i + 1) continue;
        if (midiInOpen(&open_in[i], (UINT)i, (DWORD_PTR)hear, (DWORD_PTR)i, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
            open_in[i] = NULL; // only one program can have it
            all = false;
        } else {
            midiInStart(open_in[i]);
        }
    }
    return all;
}

// ---- the window

static HWND window, frame; // `frame` holds the panel, in the middle where the window has another shape
static uint32_t corner = 0x202020;
static bool closed;

static void lay_out(void) {
    RECT r;
    GetClientRect(window, &r);
    if (!frame || r.right < 1 || r.bottom < 1) return;
    int w = r.right, h = r.bottom;
    app_fit(&w, &h);
    MoveWindow(frame, (r.right - w) / 2, (r.bottom - h) / 2, w, h, TRUE);
    app_resize(w, h);
}

// How much the title and the borders add.
static SIZE edges(void) {
    RECT r = {0, 0, 0, 0};
    AdjustWindowRectExForDpi(&r, (DWORD)GetWindowLongW(window, GWL_STYLE), FALSE, 0, GetDpiForWindow(window));
    return (SIZE){r.right - r.left, r.bottom - r.top};
}

void system_resize(int width, int height) {
    if (!window || IsZoomed(window)) return;
    SIZE more = edges();
    SetWindowPos(window, NULL, 0, 0, width + more.cx, height + more.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void keep_shape(WPARAM side, RECT *r) {
    SIZE more = edges();
    int w = r->right - r->left - more.cx, h = r->bottom - r->top - more.cy;
    if (side == WMSZ_TOP || side == WMSZ_BOTTOM) w = MulDiv(h, INNER_WIDTH, INNER_HEIGHT);
    else h = MulDiv(w, INNER_HEIGHT, INNER_WIDTH);
    r->right = r->left + w + more.cx;
    if (side == WMSZ_TOP || side == WMSZ_TOPLEFT || side == WMSZ_TOPRIGHT) r->top = r->bottom - h - more.cy;
    else r->bottom = r->top + h + more.cy;
}

static void press(WPARAM key, LPARAM about, bool down) {
    int place = app_place(about >> 16 & 0xFF), letter = 0;
    bool far_one = about >> 24 & 1; // the arrows, and not those of the number pad
    if (far_one) place = key == VK_LEFT ? 1 : key == VK_RIGHT ? 2 : key == VK_UP ? 3 : key == VK_DOWN ? 4 : 0;
    MSG m;
    while (down && PeekMessageW(&m, window, WM_CHAR, WM_DEADCHAR, PM_REMOVE)) {
        if (m.message == WM_CHAR && m.wParam < 127) letter = (int)m.wParam; // what Windows made of it
    }
    if (key == VK_DELETE) letter = 8;
    bool control = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
    if (down && control) {
        if (key == 'Z' || key == 'Y') app_undo(key == 'Y' || GetKeyState(VK_SHIFT) < 0);
        return;
    }
    if (down && (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0)) return;
    app_key(place, letter, down, down && about >> 30 & 1);
}

static void finish(void) {
    if (closed) return;
    closed = true;
    app_close();
}

static LRESULT CALLBACK on_window(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    switch (message) {
        case WM_TIMER: {
            if (closed) return 0;
            app_tick();
            uint32_t c = app_corner() & 0xFFFFFF; // the room around the panel has the colour that is around the case
            if (c != corner) corner = c, InvalidateRect(hwnd, NULL, TRUE);
            if (app_checked() >= 0) PostQuitMessage(app_checked());
            return 0;
        }
        case WM_ERASEBKGND: {
            RECT r;
            GetClientRect(hwnd, &r);
            HBRUSH brush = CreateSolidBrush(corner);
            FillRect((HDC)w, &r, brush);
            DeleteObject(brush);
            return 1;
        }
        case WM_KEYDOWN: press(w, l, true); return 0;
        case WM_KEYUP: press(w, l, false); return 0;
        case WM_SYSKEYUP: press(w, l, false); break; // it may have been held since before the alt key
        case WM_KILLFOCUS: if (!closed) app_blur(); return 0;
        case WM_SIZE: if (w != SIZE_MINIMIZED && !closed) lay_out(); return 0;
        case WM_SIZING: keep_shape(w, (RECT *)l); return TRUE;
        case WM_GETMINMAXINFO: {
            if (!window) break;
            int dpi = (int)GetDpiForWindow(hwnd);
            SIZE more = edges();
            ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){MulDiv(600, dpi, 96) + more.cx, MulDiv(380, dpi, 96) + more.cy};
            return 0;
        }
        case WM_DPICHANGED: {
            const RECT *r = (const RECT *)l;
            SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ENDSESSION: if (w) finish(); return 0;
        case WM_CLOSE: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, message, w, l);
}

static LRESULT CALLBACK on_frame(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    return message == WM_ERASEBKGND ? 1 : DefWindowProcW(hwnd, message, w, l);
}

static bool open_window(HINSTANCE me, int show) {
    WNDCLASSEXW about = {.cbSize = sizeof about, .lpfnWndProc = on_window, .hInstance = me, .lpszClassName = L"drip.app"};
    about.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    about.hIcon = LoadIconW(me, MAKEINTRESOURCEW(1));
    about.hIconSm = LoadImageW(me, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    RegisterClassExW(&about);
    WNDCLASSEXW inside = {.cbSize = sizeof inside, .lpfnWndProc = on_frame, .hInstance = me, .lpszClassName = L"drip.frame"};
    RegisterClassExW(&inside);

    HWND hwnd = CreateWindowExW(0, L"drip.app", L"drip", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL, NULL, me, NULL);
    if (!hwnd) return false;
    window = hwnd;
    MONITORINFO screen = {.cbSize = sizeof screen};
    GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &screen);
    SIZE more = edges();
    int wide = screen.rcWork.right - screen.rcWork.left, high = screen.rcWork.bottom - screen.rcWork.top, w, h;
    app_first_size(GetDpiForWindow(window) / 96.0, wide * 9 / 10 - more.cx, high * 9 / 10 - more.cy, &w, &h);
    int all_w = w + more.cx, all_h = h + more.cy;
    SetWindowPos(window, NULL, screen.rcWork.left + (wide - all_w) / 2, screen.rcWork.top + (high - all_h) / 2, all_w, all_h, SWP_NOZORDER | SWP_NOACTIVATE);
    frame = CreateWindowExW(0, L"drip.frame", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, w, h, window, NULL, me, NULL);
    if (!frame || !app_attach(frame)) return false;
    lay_out();
    SetTimer(window, 1, 15, NULL);
    ShowWindow(window, show);
    return true;
}

int WINAPI WinMain(HINSTANCE me, HINSTANCE before, LPSTR words, int show) {
    (void)before;
    bool check = strstr(words, "--check") != NULL;
    OleInitialize(NULL); // for files that are dragged here
    if (!app_open(NULL, check) || !open_window(me, show)) {
        if (!check) MessageBoxW(NULL, L"drip could not open its window.", L"drip", MB_ICONERROR);
        return 1;
    }
    system_sound();
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    KillTimer(window, 1);
    finish();
    system_listen(0, 0);
    ExitProcess((UINT)m.wParam); // the sound's thread never ends by itself
}
