// The window on Windows: a child of the host's window with its own 60 Hz timer.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlguid.h>
#include <shlobj.h>
#include <stdlib.h>
#include <string.h>

#include "window.h"

const char *const WINDOW_TYPE = "HWND";

enum { PATHS = 4096, ASK = WM_APP + 1, DRAG };

struct Pane {
    IDropTarget target; // Windows calls this when a file is dragged over us
    LONG target_refs;
    Editor *editor;
    HWND hwnd;
    HCURSOR cursors[3];
    int cursor, width, height;
    BOOL held, watching, ole, welcome;
    BOOL typing, asking;
    HWND focus; // who had the keys before we wanted letters
    int kind;   // of the file to ask for
    wchar_t path[PATHS]; // where to save, or what to drag
};

#ifdef __MINGW32__
int _fltused = 1; // Blood objects expect Microsoft's runtime, where this says that floats are used
#endif

static const wchar_t CLASS_NAME[] = L"drip.editor";
static int class_users;

double window_seconds(void) {
    LARGE_INTEGER now, rate;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&rate);
    return (double)now.QuadPart / (double)rate.QuadPart;
}

static void paint(HDC dc, Drawn p) {
    if (!p.pixels) return;
    // Naming the masks lets Windows take the pixels as they are, red first.
    struct { BITMAPINFOHEADER head; DWORD masks[3]; } info = {
        {sizeof(BITMAPINFOHEADER), p.width, -p.height, 1, 32, BI_BITFIELDS, 0, 0, 0, 0, 0},
        {0x000000FF, 0x0000FF00, 0x00FF0000},
    };
    for (int i = 0; i < p.count; i++) {
        const int32_t *r = p.rects + i * 4;
        int w = r[0] + r[2] > p.width ? p.width - r[0] : r[2];
        int h = r[1] + r[3] > p.height ? p.height - r[1] : r[3];
        if (w <= 0 || h <= 0) continue;
        // Hand over only the rows that changed, so the source always starts at its own top.
        info.head.biHeight = -h;
        SetDIBitsToDevice(dc, r[0], r[1], (DWORD)w, (DWORD)h, r[0], 0, 0, (UINT)h, p.pixels + (size_t)r[1] * (size_t)p.width, (BITMAPINFO *)&info, DIB_RGB_COLORS);
    }
}

static void point(Pane *w, int kind, int x, int y, double delta) {
    int fine = (GetKeyState(VK_SHIFT) | GetKeyState(VK_CONTROL)) < 0;
    editor_pointer(w->editor, kind, (double)x / w->width, (double)y / w->height, delta, fine);
}

// ---- letters

void window_letters(Pane *w, int wanted) {
    if (!wanted == !w->typing) return;
    w->typing = wanted;
    if (wanted) {
        HWND before = SetFocus(w->hwnd);
        if (before != w->hwnd) w->focus = before;
    } else if (GetFocus() == w->hwnd) {
        SetFocus(IsWindow(w->focus) ? w->focus : GetParent(w->hwnd));
    }
}

// ---- files

static void to_wide(const char *s, wchar_t out[PATHS]) {
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, out, PATHS)) out[0] = 0;
    for (; *out; out++) if (*out == '/') *out = '\\';
}

static void found(Pane *w, int kind, const wchar_t *path) {
    char s[PATHS * 3];
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, s, sizeof s, NULL, NULL)) return;
    for (char *c = s; *c; c++) if (*c == '\\') *c = '/';
    editor_file(w->editor, kind, s);
}

// Both of these wait for a hand while the host goes on, so they start from the window's own queue,
// where nothing of ours is half done.
void window_ask(Pane *w, int kind, const char *name) {
    if (w->asking) return;
    w->asking = TRUE;
    w->kind = kind;
    to_wide(name, w->path);
    PostMessageW(w->hwnd, ASK, 0, 0);
}

int window_copy(Pane *w, const char *text) {
    size_t n = strlen(text) + 1; // it is plain ASCII
    HGLOBAL room = GlobalAlloc(GMEM_MOVEABLE, n * sizeof(wchar_t));
    wchar_t *out = room ? GlobalLock(room) : NULL;
    if (!out) {
        if (room) GlobalFree(room);
        return 0;
    }
    for (size_t i = 0; i < n; i++) out[i] = (unsigned char)text[i];
    GlobalUnlock(room);
    BOOL mine = OpenClipboard(w->hwnd);
    BOOL done = mine && EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, room); // the clipboard owns it then
    if (mine) CloseClipboard();
    if (!done) GlobalFree(room);
    return done;
}

void window_drag(Pane *w, const char *path) {
    if (w->asking || !w->ole) return;
    w->asking = TRUE;
    to_wide(path, w->path);
    PostMessageW(w->hwnd, DRAG, 0, 0);
}

static void ask(Pane *w) {
    HWND hwnd = w->hwnd;
    int kind = w->kind;
    wchar_t path[PATHS];
    memcpy(path, w->path, sizeof path);
    OPENFILENAMEW o = {
        .lStructSize = sizeof o, .hwndOwner = GetAncestor(hwnd, GA_ROOT), .lpstrFile = path, .nMaxFile = PATHS,
        .lpstrFilter = kind ? L"All files\0*.*\0" : L"Sounds and songs\0*.syx;*.drip;*.dripsong\0All files\0*.*\0",
        .Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (kind ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST),
    };
    wchar_t *end = wcsrchr(path, '.');
    wchar_t ending[16] = L"";
    if (end) wcsncpy(ending, end + 1, 15);
    if (*ending) o.lpstrDefExt = ending;
    BOOL ok = kind ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
    // The host may have closed us meanwhile.
    if (!IsWindow(hwnd) || (Pane *)GetWindowLongPtrW(hwnd, GWLP_USERDATA) != w) return;
    w->asking = FALSE;
    if (ok) found(w, kind, path);
}

// Says when the drag ends. Windows can do that by itself, but Wine can't.
static HRESULT STDMETHODCALLTYPE source_query(IDropSource *s, REFIID iid, void **out) {
    BOOL mine = IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDropSource);
    *out = mine ? s : NULL;
    return mine ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE source_stays(IDropSource *s) { (void)s; return 1; }
static HRESULT STDMETHODCALLTYPE source_goes_on(IDropSource *s, BOOL escape, DWORD keys) {
    (void)s;
    return escape ? DRAGDROP_S_CANCEL : keys & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP;
}
static HRESULT STDMETHODCALLTYPE source_cursor(IDropSource *s, DWORD effect) { (void)s, (void)effect; return DRAGDROP_S_USEDEFAULTCURSORS; }
static IDropSourceVtbl SOURCE = {source_query, source_stays, source_stays, source_goes_on, source_cursor};

static void drag(Pane *w) {
    HWND hwnd = w->hwnd;
    if (w->held) {
        w->held = FALSE;
        ReleaseCapture();
    }
    editor_blur(w->editor); // the hand holds the file now
    // The shell makes for a file whatever it takes to drag it.
    IShellItem *item = NULL;
    IDataObject *data = NULL;
    if (GetKeyState(VK_LBUTTON) < 0 && SUCCEEDED(SHCreateItemFromParsingName(w->path, NULL, &IID_IShellItem, (void **)&item)) && SUCCEEDED(IShellItem_BindToHandler(item, NULL, &BHID_DataObject, &IID_IDataObject, (void **)&data))) {
        DWORD effect;
        IDropSource source = {&SOURCE};
        SHDoDragDrop(hwnd, data, &source, DROPEFFECT_COPY, &effect);
    }
    if (data) IDataObject_Release(data);
    if (item) IShellItem_Release(item);
    if (IsWindow(hwnd) && (Pane *)GetWindowLongPtrW(hwnd, GWLP_USERDATA) == w) w->asking = FALSE;
}

// ---- files dropped here

static FORMATETC FILES = {CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};

static HRESULT STDMETHODCALLTYPE target_query(IDropTarget *t, REFIID iid, void **out) {
    BOOL mine = IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDropTarget);
    *out = mine ? t : NULL;
    if (mine) IDropTarget_AddRef(t);
    return mine ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE target_add(IDropTarget *t) { return (ULONG)InterlockedIncrement(&((Pane *)t)->target_refs); }
static ULONG STDMETHODCALLTYPE target_release(IDropTarget *t) {
    LONG left = InterlockedDecrement(&((Pane *)t)->target_refs);
    if (left == 0) free(t);
    return (ULONG)left;
}
static HRESULT STDMETHODCALLTYPE target_over(IDropTarget *t, DWORD keys, POINTL at, DWORD *effect) {
    (void)keys, (void)at;
    *effect = ((Pane *)t)->welcome ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE target_enter(IDropTarget *t, IDataObject *data, DWORD keys, POINTL at, DWORD *effect) {
    ((Pane *)t)->welcome = IDataObject_QueryGetData(data, &FILES) == S_OK;
    return target_over(t, keys, at, effect);
}
static HRESULT STDMETHODCALLTYPE target_leave(IDropTarget *t) { (void)t; return S_OK; }
static HRESULT STDMETHODCALLTYPE target_drop(IDropTarget *t, IDataObject *data, DWORD keys, POINTL at, DWORD *effect) {
    Pane *w = (Pane *)t;
    STGMEDIUM m;
    target_over(t, keys, at, effect);
    if (!w->editor || IDataObject_GetData(data, &FILES, &m) != S_OK) return S_OK;
    HDROP files = (HDROP)m.hGlobal;
    wchar_t path[PATHS];
    UINT n = DragQueryFileW(files, 0xFFFFFFFF, NULL, 0);
    for (UINT i = 0; i < n && i < 64 && w->editor; i++) if (DragQueryFileW(files, i, path, PATHS)) found(w, 0, path);
    ReleaseStgMedium(&m);
    return S_OK;
}
static IDropTargetVtbl TARGET = {target_query, target_add, target_release, target_enter, target_over, target_leave, target_drop};

static LRESULT CALLBACK handle(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    Pane *w = (Pane *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!w) return DefWindowProcW(hwnd, message, wp, lp);
    switch (message) {
        case WM_TIMER: {
            HDC dc = GetDC(hwnd);
            paint(dc, editor_tick(w->editor));
            ReleaseDC(hwnd, dc);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            paint(BeginPaint(hwnd, &ps), editor_picture(w->editor));
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEMOVE:
            if (!w->watching) {
                TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hwnd, 0};
                w->watching = TrackMouseEvent(&t);
            }
            point(w, POINTER_MOVE, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0);
            return 0;
        case WM_MOUSELEAVE:
            w->watching = FALSE;
            if (!w->held) editor_pointer(w->editor, POINTER_MOVE, -1, -1, 0, 0);
            return 0;
        case WM_LBUTTONDOWN:
            if (w->typing && GetFocus() != hwnd) SetFocus(hwnd); // the letters may have gone elsewhere
            w->held = TRUE;
            SetCapture(hwnd);
            point(w, POINTER_DOWN, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0);
            return 0;
        case WM_LBUTTONUP:
            w->held = FALSE;
            point(w, POINTER_UP, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0);
            ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED:
            if (w->held) {
                w->held = FALSE;
                editor_blur(w->editor);
            }
            return 0;
        case WM_MOUSEWHEEL: {
            POINT at = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &at);
            point(w, POINTER_WHEEL, at.x, at.y, -GET_WHEEL_DELTA_WPARAM(wp) * 100.0 / WHEEL_DELTA);
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) != HTCLIENT) break;
            SetCursor(w->cursors[w->cursor]);
            return TRUE;
        case ASK: ask(w); return 0;
        case DRAG: drag(w); return 0;
        case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
        case WM_CHAR: {
            // With ctrl held, this is the letter's place in the alphabet.
            BOOL ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
            if (editor_key(w->editor, (int)wp, GetKeyState(VK_SHIFT) < 0, ctrl, 1)) return 0;
            break;
        }
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}

static HINSTANCE module(void) {
    HMODULE m = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(void *)&class_users, &m);
    return m;
}

Pane *window_open(Editor *editor, void *parent, void *run_loop, int width, int height) {
    (void)run_loop;
    Pane *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    if (class_users++ == 0) {
        WNDCLASSW c = {0};
        c.lpfnWndProc = handle;
        c.hInstance = module();
        c.lpszClassName = CLASS_NAME;
        RegisterClassW(&c);
    }
    w->target.lpVtbl = &TARGET;
    w->target_refs = 1;
    w->editor = editor;
    w->width = width;
    w->height = height;
    w->cursors[0] = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    w->cursors[1] = LoadCursorW(NULL, (LPCWSTR)IDC_HAND);
    w->cursors[2] = LoadCursorW(NULL, (LPCWSTR)IDC_SIZEALL);
    w->hwnd = CreateWindowExW(0, CLASS_NAME, L"drip", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, width, height, (HWND)parent, NULL, module(), NULL);
    if (!w->hwnd) {
        if (--class_users == 0) UnregisterClassW(CLASS_NAME, module());
        free(w);
        return NULL;
    }
    SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, (LONG_PTR)w);
    w->ole = SUCCEEDED(OleInitialize(NULL));
    if (w->ole) RegisterDragDrop(w->hwnd, &w->target);
    SetTimer(w->hwnd, 1, 15, NULL);
    ShowWindow(w->hwnd, SW_SHOWNA);
    return w;
}

void window_close(Pane *w) {
    window_letters(w, 0);
    KillTimer(w->hwnd, 1);
    if (w->ole) RevokeDragDrop(w->hwnd);
    SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, 0);
    DestroyWindow(w->hwnd);
    if (w->ole) OleUninitialize();
    if (--class_users == 0) UnregisterClassW(CLASS_NAME, module());
    w->editor = NULL;
    IDropTarget_Release(&w->target); // which frees it once Windows has let go too
}

void window_resize(Pane *w, int width, int height) {
    w->width = width;
    w->height = height;
    MoveWindow(w->hwnd, 0, 0, width, height, TRUE);
}

void window_cursor(Pane *w, int cursor) {
    if (cursor == w->cursor || cursor < 0 || cursor > 2) return;
    w->cursor = cursor;
    POINT at;
    if (GetCursorPos(&at) && WindowFromPoint(at) == w->hwnd) SetCursor(w->cursors[cursor]);
}
