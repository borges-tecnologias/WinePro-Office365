/* wine-theme-picker: discreet in-window theme and scale switcher for Wine apps.
 *
 * Each open top-level window gets a small three-dot button in its
 * top-right corner. winex11 docks the button into the program's own X11
 * window, so both move as one; other drivers fall back to an overlay
 * that follows the window on a timer. Clicking the button opens a
 * palette with the themes, applied immediately (system colors +
 * ThemeManager + WinRT flags), the same way winecfg / winebottle do,
 * and the DPI, which the desktop window applies at once. A changed DPI is
 * also printed on stdout, for winebottle. Right-click a button to exit.
 *
 * Built with MinGW (x86_64-w64-mingw32-gcc) by build-deb.sh and
 * installed next to wine as wine-theme-picker.exe. Single instance
 * per bottle (named mutex).
 */
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define NUM_COLORS 31
#define AA 4            /* supersampling */
#define TRACK_MS 150
#define TITLE_SCANS 10  /* how long to wait for the title bar to be painted */
#define COLOR_TICKS 5   /* check the background every COLOR_TICKS * TRACK_MS */

/* Sizes at 96 DPI, scaled by S() */
#define BTN_W 28
#define BTN_H 22
#define MARGIN 6
#define COLS 4
#define ROWS ((int)(NUM_THEMES + COLS - 1) / COLS)
#define CELL_W 80
#define CELL_H 82
#define PAD 10
#define DPI_H 46
#define HINT_H 26
#define POP_W (2 * PAD + COLS * CELL_W)
#define POP_H (2 * PAD + ROWS * CELL_H + DPI_H + HINT_H)

#define DPI_MIN 72      /* same limits as winebottle */
#define DPI_MAX 480
enum { HIT_NONE = -1, HIT_MINUS = 100, HIT_PLUS };

/* Private interface of winex11, see dlls/winex11.drv/x11drv.h */
#define X11DRV_ESCAPE 6789
#define X11DRV_DOCK_OVERLAY 4
struct x11drv_escape_dock_overlay
{
    int code;
    HWND hwnd;
    HWND target;
    int right;
    int top;
    int title;
};
struct x11drv_escape_title_info
{
    int height;
    int controls;
    COLORREF color;
    POINT origin;
    POINT pos;
};

/* COLOR_* index order (see SysColorsNames in dlls/uxtheme/system.c). */
static const WCHAR *color_names[NUM_COLORS] = {
    L"Scrollbar", L"Background", L"ActiveTitle", L"InactiveTitle",
    L"Menu", L"Window", L"WindowFrame", L"MenuText", L"WindowText",
    L"TitleText", L"ActiveBorder", L"InactiveBorder", L"AppWorkSpace",
    L"Hilight", L"HilightText", L"ButtonFace", L"ButtonShadow",
    L"GrayText", L"ButtonText", L"InactiveTitleText", L"ButtonHilight",
    L"ButtonDkShadow", L"ButtonLight", L"InfoText", L"InfoWindow",
    L"ButtonAlternateFace", L"HotTrackingColor", L"GradientActiveTitle",
    L"GradientInactiveTitle", L"MenuHilight", L"MenuBar"
};

/* "r g b" triples, in color_names order. Dark gray palette (winebottle
 * "dark" / winecfg WinRT Dark) and light palette (WinRT Light). */
static const char *dark_vals[NUM_COLORS] = {
    "53 53 56", "30 30 32", "60 60 64", "45 45 48", "39 39 39",
    "45 45 48", "20 20 22", "232 232 232", "232 232 232", "232 232 232",
    "53 53 56", "45 45 48", "30 30 32", "65 65 65", "255 255 255",
    "53 53 56", "30 30 32", "160 160 160", "232 232 232", "160 160 160",
    "75 75 80", "20 20 22", "75 75 80", "232 232 232", "45 45 48",
    "53 53 56", "65 65 65", "60 60 64", "45 45 48", "65 65 65", "39 39 39"
};
static const char *light_vals[NUM_COLORS] = {
    "212 208 200", "58 110 165", "10 36 106", "128 128 128", "212 208 200",
    "255 255 255", "0 0 0", "0 0 0", "0 0 0", "255 255 255",
    "212 208 200", "212 208 200", "128 128 128", "10 36 106", "255 255 255",
    "212 208 200", "128 128 128", "128 128 128", "0 0 0", "212 208 200",
    "255 255 255", "64 64 64", "212 208 200", "0 0 0", "255 255 225",
    "181 181 181", "0 0 200", "166 202 240", "192 192 192", "10 36 106",
    "212 208 200"
};
static const char *sepia_vals[NUM_COLORS] = {
    "235 228 210", "120 95 60", "140 105 55", "180 165 140", "250 246 235",
    "255 251 240", "90 70 40", "40 30 20", "40 30 20", "255 255 255",
    "235 228 210", "235 228 210", "180 165 140", "140 105 55", "255 255 255",
    "235 228 210", "170 155 130", "140 130 110", "40 30 20", "250 246 235",
    "255 255 255", "110 95 70", "235 228 210", "40 30 20", "255 255 225",
    "220 210 165", "120 80 30", "190 150 90", "210 195 170", "140 105 55",
    "250 246 235"
};
static const char *preto_vals[NUM_COLORS] = {
    "24 24 26", "12 12 14", "38 38 42", "24 24 26", "18 18 20",
    "22 22 24", "8 8 10", "240 240 240", "240 240 240", "240 240 240",
    "24 24 26", "24 24 26", "12 12 14", "55 55 60", "255 255 255",
    "24 24 26", "12 12 14", "150 150 150", "240 240 240", "150 150 150",
    "70 70 75", "8 8 10", "70 70 75", "240 240 240", "22 22 24",
    "24 24 26", "55 55 60", "38 38 42", "24 24 26", "55 55 60", "18 18 20"
};
static const char *azul_vals[NUM_COLORS] = {
    "38 52 76", "16 26 44", "52 84 140", "32 46 70", "26 38 60",
    "32 46 70", "12 20 36", "230 238 248", "230 238 248", "255 255 255",
    "38 52 76", "32 46 70", "16 26 44", "70 110 180", "255 255 255",
    "38 52 76", "20 30 48", "150 165 165", "230 238 248", "150 165 165",
    "85 115 165", "12 20 36", "85 115 165", "230 238 248", "32 46 70",
    "38 52 76", "70 110 180", "52 84 140", "32 46 70", "70 110 180",
    "26 38 60"
};
static const char *verde_vals[NUM_COLORS] = {
    "36 56 44", "14 28 20", "48 92 62", "30 50 38", "24 42 32",
    "30 50 38", "10 22 16", "232 242 235", "232 242 235", "255 255 255",
    "36 56 44", "30 50 38", "14 28 20", "62 120 80", "255 255 255",
    "36 56 44", "18 32 24", "150 175 158", "232 242 235", "150 175 158",
    "80 140 95", "10 22 16", "80 140 95", "232 242 235", "30 50 38",
    "36 56 44", "62 120 80", "48 92 62", "30 50 38", "62 120 80",
    "24 42 32"
};
static const char *roxo_vals[NUM_COLORS] = {
    "52 40 76", "22 16 38", "92 64 150", "44 32 68", "36 26 58",
    "44 32 68", "14 10 26", "240 234 250", "240 234 250", "255 255 255",
    "52 40 76", "44 32 68", "22 16 38", "120 85 200", "255 255 255",
    "52 40 76", "26 18 44", "168 152 165", "240 234 250", "168 152 165",
    "140 110 200", "14 10 26", "140 110 200", "240 234 250", "44 32 68",
    "52 40 76", "120 85 200", "92 64 150", "44 32 68", "120 85 200",
    "36 26 58"
};

typedef struct
{
    const WCHAR *name;
    const char **values; /* NUM_COLORS "r g b" strings */
    BOOL dark;           /* WinRT flag: dark -> AppsUseLightTheme=0 */
    BOOL active;         /* keep .msstyles theme active */
    const WCHAR *color;  /* NULL, L"Blue" or L"Black" */
} Theme;

static const Theme themes[] = {
    { L"Aero Claro",       light_vals, FALSE, TRUE,  L"Blue"  },
    { L"Aero Dark",        dark_vals,  TRUE,  TRUE,  L"Black" },
    { L"Claro",            light_vals, FALSE, FALSE, NULL     },
    { L"S\xE9pia",         sepia_vals, FALSE, FALSE, NULL     },
    { L"Escuro (Cinza)",   dark_vals,  TRUE,  FALSE, NULL     },
    { L"Preto",            preto_vals, TRUE,  FALSE, NULL     },
    { L"Azul Noturno",     azul_vals,  TRUE,  FALSE, NULL     },
    { L"Verde Noturno",    verde_vals, TRUE,  FALSE, NULL     },
    { L"Roxo Noturno",     roxo_vals,  TRUE,  FALSE, NULL     },
    { L"Sem tema (Dark)",  dark_vals,  TRUE,  FALSE, NULL     },
    { L"Sem tema (Light)", light_vals, FALSE, FALSE, NULL     },
};
#define NUM_THEMES (sizeof(themes) / sizeof(themes[0]))

/* One small icon per tracked top-level app window. */
typedef struct
{
    HWND target; /* the app window the icon belongs to */
    HWND btn;    /* button window */
    BOOL docked; /* the X server keeps it in place */
    POINT pos;   /* where it is docked, from the top right client corner */
    SIZE frame;  /* offset of the client area, moves the docked button */
    COLORREF bg; /* color of the program next to the button */
    BOOL title;  /* docked into the window manager title bar */
    POINT origin; /* of the title bar, the shadow around it goes away when maximized */
    int controls; /* width of its window controls */
    int waited;  /* scans spent waiting for the title bar */
} Tracked;

static Tracked *g_tracked = NULL;
static int g_tracked_count = 0;
static int g_tracked_cap = 0;
static HWND g_main = NULL; /* hidden message window driving the scan timer */
static HWND g_popup = NULL;

static UINT g_dpi = 96;   /* DPI this process draws at */
static int g_hot = HIT_NONE; /* popup item under the mouse */

static int S(int v) { return MulDiv(v, g_dpi, 96); }

static COLORREF parse_rgb(const char *s)
{
    int r = 0, g = 0, b = 0;
    if (sscanf(s, "%d %d %d", &r, &g, &b) == 3) return RGB(r, g, b);
    return RGB(255, 255, 255);
}

static void write_colors_key(const WCHAR *path, const Theme *t)
{
    HKEY hkey;
    int i;
    if (RegCreateKeyW(HKEY_CURRENT_USER, path, &hkey)) return;
    for (i = 0; i < NUM_COLORS; i++)
    {
        WCHAR buf[16];
        MultiByteToWideChar(CP_ACP, 0, t->values[i], -1, buf, 16);
        RegSetValueExW(hkey, color_names[i], 0, REG_SZ,
                       (const BYTE *)buf, (lstrlenW(buf) + 1) * sizeof(WCHAR));
    }
    RegCloseKey(hkey);
}

/* uxtheme.dll entry points, resolved at runtime. They are exported by
 * ordinal only, looking them up by name always fails. */
typedef void *HTHEMEFILE;
typedef HRESULT (WINAPI *PFN_OpenThemeFile)(LPCWSTR, LPCWSTR, LPCWSTR, HTHEMEFILE *, DWORD);
typedef HRESULT (WINAPI *PFN_CloseThemeFile)(HTHEMEFILE);
typedef HRESULT (WINAPI *PFN_ApplyTheme)(HTHEMEFILE, char *, HWND);

static BOOL call_apply_theme(HTHEMEFILE hTheme)
{
    HMODULE dll = LoadLibraryW(L"uxtheme.dll");
    PFN_ApplyTheme pfn;
    if (!dll) return FALSE;
    pfn = (PFN_ApplyTheme)GetProcAddress(dll, MAKEINTRESOURCEA(4));
    if (pfn) pfn(hTheme, (char *)"\0", NULL);
    return pfn != NULL;
}

static BOOL call_open_theme_file(LPCWSTR file, LPCWSTR color, HTHEMEFILE *out)
{
    HMODULE dll = LoadLibraryW(L"uxtheme.dll");
    PFN_OpenThemeFile pfn;
    if (!dll) return FALSE;
    pfn = (PFN_OpenThemeFile)GetProcAddress(dll, MAKEINTRESOURCEA(2));
    if (!pfn) return FALSE;
    return SUCCEEDED(pfn(file, color, L"NormalSize", out, 0));
}

static void call_close_theme_file(HTHEMEFILE hTheme)
{
    HMODULE dll = LoadLibraryW(L"uxtheme.dll");
    PFN_CloseThemeFile pfn;
    if (!dll) return;
    pfn = (PFN_CloseThemeFile)GetProcAddress(dll, MAKEINTRESOURCEA(3));
    if (pfn) pfn(hTheme);
}

static void write_theme_registry(const Theme *t)
{
    HKEY hkey;
    DWORD light = t->dark ? 0 : 1;

    /* Live palette and the unthemed backup uxtheme restores on theme
     * deactivation must agree (same fix as winecfg / winebottle). */
    write_colors_key(L"Control Panel\\Colors", t);
    write_colors_key(L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager\\Control Panel\\Colors", t);

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", &hkey))
    {
        WCHAR active[2] = { t->active ? '1' : '0', 0 };
        RegSetValueExW(hkey, L"ThemeActive", 0, REG_SZ,
                       (const BYTE *)active, sizeof(WCHAR) * 2);
        if (t->active && t->color)
        {
            RegSetValueExW(hkey, L"DllName", 0, REG_SZ,
                (const BYTE *)L"C:\\windows\\resources\\themes\\aero\\aero.msstyles",
                (lstrlenW(L"C:\\windows\\resources\\themes\\aero\\aero.msstyles") + 1) * sizeof(WCHAR));
            RegSetValueExW(hkey, L"ColorName", 0, REG_SZ,
                (const BYTE *)t->color, (lstrlenW(t->color) + 1) * sizeof(WCHAR));
            RegSetValueExW(hkey, L"SizeName", 0, REG_SZ,
                (const BYTE *)L"NormalSize", sizeof(WCHAR) * 11);
            RegSetValueExW(hkey, L"LoadedBefore", 0, REG_SZ,
                (const BYTE *)L"1", sizeof(WCHAR) * 2);
        }
        else
        {
            RegDeleteValueW(hkey, L"DllName");
            RegDeleteValueW(hkey, L"ColorName");
            RegDeleteValueW(hkey, L"SizeName");
            RegDeleteValueW(hkey, L"LoadedBefore");
        }
        RegCloseKey(hkey);
    }

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", &hkey))
    {
        RegSetValueExW(hkey, L"AppsUseLightTheme", 0, REG_DWORD,
                       (const BYTE *)&light, sizeof(light));
        RegSetValueExW(hkey, L"SystemUsesLightTheme", 0, REG_DWORD,
                       (const BYTE *)&light, sizeof(light));
        RegCloseKey(hkey);
    }
}

static void refresh_all_windows(void);

static void apply_theme(const Theme *t)
{
    int i;
    COLORREF sys[NUM_COLORS];
    int idx[NUM_COLORS];

    /* 1. Write the palette and flags first, so the unthemed backup
     *    uxtheme restores on deactivation is already the new palette. */
    write_theme_registry(t);

    /* 2. Activate/deactivate the real theme file. ApplyTheme broadcasts
     *    WM_THEMECHANGED to every window, so already-running apps
     *    refresh their theme data instead of waiting for a restart. */
    if (t->active && t->color)
    {
        HTHEMEFILE hTheme;
        if (call_open_theme_file(
                L"C:\\windows\\resources\\themes\\aero\\aero.msstyles",
                t->color, &hTheme))
        {
            call_apply_theme(hTheme);
            call_close_theme_file(hTheme);
        }
    }
    else
    {
        call_apply_theme(NULL);
    }

    /* 3. Re-assert the exact palette: applying the .msstyles file
     *    paints its ini colors over the registry values. */
    write_theme_registry(t);

    for (i = 0; i < NUM_COLORS; i++)
    {
        sys[i] = parse_rgb(t->values[i]);
        idx[i] = i;
    }
    SetSysColors(NUM_COLORS, idx, sys);
    refresh_all_windows();
}

static BOOL CALLBACK theme_changed_child(HWND hwnd, LPARAM lp)
{
    (void)lp;
    PostMessageW(hwnd, WM_THEMECHANGED, 0, 0);
    return TRUE;
}

static BOOL CALLBACK theme_changed_enum(HWND hwnd, LPARAM lp)
{
    PostMessageW(hwnd, WM_THEMECHANGED, 0, 0);
    EnumChildWindows(hwnd, theme_changed_child, lp);
    return TRUE;
}

/* SetSysColors only tells top-level windows, and ApplyTheme did it
 * before the final palette was in place. Programs with their own dark
 * mode (WinRAR...) follow the "ImmersiveColorSet" setting change. */
static void refresh_all_windows(void)
{
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                        (LPARAM)L"ImmersiveColorSet",
                        SMTO_ABORTIFHUNG, 2000, NULL);
    EnumWindows(theme_changed_enum, 0);
    /* Painting waits until the posted messages are handled, so every
     * control has already dropped its old colors by then. */
    RedrawWindow(NULL, NULL, NULL,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

/* Which theme (if any) is currently active, for the check mark. */
static int current_theme_index(void)
{
    WCHAR buf[64], color[64], window[16];
    DWORD sz = sizeof(buf);
    BOOL active;
    int i;

    active = !RegGetValueW(HKEY_CURRENT_USER,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager",
                 L"ThemeActive", RRF_RT_REG_SZ, NULL, buf, &sz) && buf[0] == '1';
    sz = sizeof(color);
    if (active && RegGetValueW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager",
                      L"ColorName", RRF_RT_REG_SZ, NULL, color, &sz))
        return -1;
    sz = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Colors", L"Window",
                     RRF_RT_REG_SZ, NULL, buf, &sz))
        return -1;
    for (i = 0; i < (int)NUM_THEMES; i++)
    {
        if (themes[i].active != active) continue;
        if (active && !lstrcmpiW(color, themes[i].color)) return i;
        MultiByteToWideChar(CP_ACP, 0, themes[i].values[5], -1, window, 16);
        if (!active && !lstrcmpW(buf, window)) return i;
    }
    return -1;
}

static int current_dpi(void)
{
    DWORD dpi, sz = sizeof(dpi);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"LogPixels",
                     RRF_RT_REG_DWORD, NULL, &dpi, &sz) || !dpi)
        return 96;
    return dpi;
}

/* The desktop window applies the new scale to the running programs. */
static void apply_dpi(void)
{
    SendMessageTimeoutW(GetDesktopWindow(), WM_SETTINGCHANGE, 0, (LPARAM)L"LogPixels",
                        SMTO_ABORTIFHUNG, 5000, NULL);
}

/* Next multiple of 10% in that direction. */
static void step_dpi(int dir)
{
    int old = current_dpi(), pct = MulDiv(old, 100, 96), dpi, len;
    char line[16];
    DWORD value, written;

    pct = dir > 0 ? (pct / 10 + 1) * 10 : (pct + 9) / 10 * 10 - 10;
    dpi = MulDiv(pct, 96, 100);
    if (dpi < DPI_MIN) dpi = DPI_MIN;
    if (dpi > DPI_MAX) dpi = DPI_MAX;
    if (dpi == old) return;
    value = dpi;
    if (RegSetKeyValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"LogPixels",
                        REG_DWORD, &value, sizeof(value)))
        return;
    len = snprintf(line, sizeof(line), "%d\n", dpi);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, len, &written, NULL);
    apply_dpi();
}

static BOOL is_own_window(HWND hwnd)
{
    WCHAR cls[64];

    if (!GetClassNameW(hwnd, cls, 64))
        return FALSE;
    return !lstrcmpiW(cls, L"WineThemeButton") ||
           !lstrcmpiW(cls, L"WineThemePopup") ||
           !lstrcmpiW(cls, L"WineThemeMain");
}

static int find_tracked(HWND target)
{
    int i;
    for (i = 0; i < g_tracked_count; i++)
        if (g_tracked[i].target == target)
            return i;
    return -1;
}

/* Ask winex11 to make the button part of the target's X11 window. */
static BOOL dock_button(HWND btn, HWND target, POINT pos, BOOL title,
                        struct x11drv_escape_title_info *info)
{
    struct x11drv_escape_dock_overlay escape = { X11DRV_DOCK_OVERLAY, btn, target, pos.x, pos.y, title };
    HDC hdc = CreateDCW(L"DISPLAY", NULL, NULL, NULL);
    BOOL ret = ExtEscape(hdc, X11DRV_ESCAPE, sizeof(escape), (const char *)&escape,
                         sizeof(*info), (char *)info) > 0;
    DeleteDC(hdc);
    return ret;
}

static void resize_button(HWND btn, int w, int h)
{
    SetWindowPos(btn, 0, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowRgn(btn, CreateRoundRectRgn(0, 0, w + 1, h + 1, h * 10 / BTN_H, h * 10 / BTN_H), FALSE);
}

/* Put the button beside the controls of the window manager title bar.
 * Returns FALSE if there is no title bar. */
static BOOL place_in_title(Tracked *t)
{
    struct x11drv_escape_title_info info = { 0 };
    POINT pos = { 0, 0 };
    int h;

    if (!dock_button(NULL, t->target, pos, TRUE, &info)) return t->title;
    if (info.color != t->bg)
    {
        t->bg = info.color;
        InvalidateRect(t->btn, NULL, FALSE);
    }
    if (!t->title) /* once docked, the button itself would be measured */
    {
        if (!info.controls) /* not painted yet */
        {
            if (t->waited++ < TITLE_SCANS) return TRUE;
            info.controls = 120;
        }
        t->controls = info.controls;
        h = min(S(BTN_H), info.height - 10);
        resize_button(t->btn, MulDiv(h, BTN_W, BTN_H), h);
    }
    else if (info.origin.x == t->origin.x && info.origin.y == t->origin.y) return TRUE;
    t->origin = info.origin;
    pos.x = t->controls + 8;
    if (!(t->docked = t->title = dock_button(t->btn, t->target, pos, TRUE, &info))) return FALSE;
    /* only tells win32 where it is, for the mouse input */
    SetWindowPos(t->btn, HWND_TOPMOST, info.pos.x, info.pos.y, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return TRUE;
}

/* Keep the button in the title bar, or without one in the top-right corner
 * of the target's client area. */
static void place_button(Tracked *t)
{
    RECT cr, wr;
    POINT pt = { 0, 0 }, pos = { S(MARGIN) + GetSystemMetricsForDpi(SM_CXVSCROLL, g_dpi), S(MARGIN) };
    SIZE frame;
    struct x11drv_escape_title_info info;

    if (IsIconic(t->target)) /* a docked button is hidden with its window */
    {
        if (!t->docked) ShowWindow(t->btn, SW_HIDE);
        return;
    }
    if (place_in_title(t)) return;
    if (!GetClientRect(t->target, &cr) || !GetWindowRect(t->target, &wr) ||
        !ClientToScreen(t->target, &pt) ||
        cr.right < S(BTN_W + 4 * MARGIN) || cr.bottom < S(BTN_H + 2 * MARGIN))
    {
        /* scan_windows() makes a new one if the window grows again */
        if (t->docked) DestroyWindow(t->btn);
        else ShowWindow(t->btn, SW_HIDE);
        return;
    }
    frame.cx = wr.right - pt.x - cr.right;
    frame.cy = pt.y - wr.top;
    /* Programs that draw their own title bar (Office) have their buttons
     * in that corner. There is no way to ask where they end.
     * shortcut: fixed width, upgrade if a program has a wider bar */
    if (frame.cy < GetSystemMetricsForDpi(SM_CYCAPTION, g_dpi) / 2)
    {
        BOOL main_window = GetWindowLongW(t->target, GWL_STYLE) & WS_MAXIMIZEBOX;
        pos.x = S(main_window ? 300 : 120);
        if (main_window) pos.y = S(13); /* centered in the Office title bar */
    }
    if (pos.x > cr.right / 2) pos.x = cr.right / 2;

    if (!t->docked || pos.x != t->pos.x || pos.y != t->pos.y ||
        frame.cx != t->frame.cx || frame.cy != t->frame.cy)
    {
        t->pos = pos;
        t->frame = frame;
        t->docked = dock_button(t->btn, t->target, pos, FALSE, &info);
    }
    pt.x += cr.right - pos.x - S(BTN_W);
    pt.y += pos.y;
    /* The X server moves a docked button, this only tells win32 where it
     * is, for the mouse input. */
    if (t->docked && GetWindowRect(t->btn, &wr) && wr.left == pt.x && wr.top == pt.y) return;
    SetWindowPos(t->btn, HWND_TOPMOST, pt.x, pt.y, S(BTN_W), S(BTN_H),
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

/* Programs may not follow the system colors, so blend in with what is
 * next to the button. */
static void update_background(Tracked *t)
{
    HDC hdc = GetDCEx(t->target, NULL, DCX_CACHE); /* children included */
    RECT cr;
    COLORREF c;

    GetClientRect(t->target, &cr);
    c = GetPixel(hdc, cr.right - t->pos.x - S(BTN_W + 4), t->pos.y + S(BTN_H) / 2);
    ReleaseDC(t->target, hdc);
    if (c == CLR_INVALID || c == t->bg) return;
    t->bg = c;
    InvalidateRect(t->btn, NULL, FALSE);
}

static void create_button_for(HWND target)
{
    Tracked *t;
    RECT r;

    /* wait until there is room, instead of creating it on every scan */
    if (!GetClientRect(target, &r) ||
        r.right < S(BTN_W + 4 * MARGIN) || r.bottom < S(BTN_H + 2 * MARGIN))
        return;
    if (g_tracked_count >= g_tracked_cap)
    {
        int ncap = g_tracked_cap ? g_tracked_cap * 2 : 8;
        Tracked *nt = realloc(g_tracked, ncap * sizeof(*nt));
        if (!nt)
            return;
        g_tracked = nt;
        g_tracked_cap = ncap;
    }
    t = &g_tracked[g_tracked_count];
    memset(t, 0, sizeof(*t));
    t->target = target;
    t->bg = GetSysColor(COLOR_WINDOW);
    t->btn = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                             L"WineThemeButton", L"WineThemeButton", WS_POPUP,
                             0, 0, S(BTN_W), S(BTN_H), NULL, NULL,
                             GetModuleHandleW(NULL), NULL);
    if (!t->btn)
        return;
    resize_button(t->btn, S(BTN_W), S(BTN_H));
    g_tracked_count++;
    place_button(t);
    if (t->docked) ShowWindow(t->btn, SW_SHOWNA);
}

static BOOL CALLBACK scan_enum(HWND hwnd, LPARAM lp)
{
    RECT r;

    (void)lp;
    if (is_own_window(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd))
        return TRUE;
    if (GetWindow(hwnd, GW_OWNER))
        return TRUE; /* owned popups / menus belong to their parent */
    if (GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
        return TRUE;
    if (!GetWindowRect(hwnd, &r) || r.right - r.left < 100 ||
        r.bottom - r.top < 100)
        return TRUE;
    if (find_tracked(hwnd) < 0)
        create_button_for(hwnd);
    else
        place_button(&g_tracked[find_tracked(hwnd)]);
    return TRUE;
}

static void scan_windows(void)
{
    static HWND last_active;
    static unsigned int ticks;
    HWND active = GetForegroundWindow();
    UINT dpi = GetDpiForWindow(GetDesktopWindow());
    int i;

    /* Without a window manager, activating a program raises it above our
     * icons on the X11 side only. Mapping them again brings them back. */
    if (active != last_active && !is_own_window(active))
        for (i = 0; i < g_tracked_count; i++)
            if (!g_tracked[i].docked) ShowWindow(g_tracked[i].btn, SW_HIDE);
    last_active = active;

    EnumWindows(scan_enum, 0);
    /* An open popup keeps its size, or its buttons would run from the mouse. */
    if (dpi && dpi != g_dpi && !g_popup)
    {
        g_dpi = dpi;
        for (i = 0; i < g_tracked_count; i++) DestroyWindow(g_tracked[i].btn);
    }
    /* Drop buttons that are gone, or whose target is. */
    for (i = g_tracked_count - 1; i >= 0; i--)
    {
        if (!IsWindow(g_tracked[i].target) || !IsWindow(g_tracked[i].btn))
        {
            if (IsWindow(g_tracked[i].btn))
                DestroyWindow(g_tracked[i].btn);
            g_tracked[i] = g_tracked[g_tracked_count - 1];
            g_tracked_count--;
        }
        else if (!(ticks % COLOR_TICKS) && !g_tracked[i].title && !IsIconic(g_tracked[i].target))
            update_background(&g_tracked[i]);
    }
    ticks++;
}

static COLORREF mix(COLORREF a, COLORREF b, int pct)
{
    return RGB((GetRValue(a) * pct + GetRValue(b) * (100 - pct)) / 100,
               (GetGValue(a) * pct + GetGValue(b) * (100 - pct)) / 100,
               (GetBValue(a) * pct + GetBValue(b) * (100 - pct)) / 100);
}

static void fill_ellipse(HDC hdc, COLORREF color, int cx, int cy, int r)
{
    SelectObject(hdc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(hdc, color);
    Ellipse(hdc, cx - r, cy - r, cx + r + 1, cy + r + 1);
}

static void fill_box(HDC hdc, COLORREF color, int l, int t, int r, int b)
{
    RECT rc = { l, t, r, b };
    SetDCBrushColor(hdc, color);
    FillRect(hdc, &rc, GetStockObject(DC_BRUSH));
}

/* Run "draw" on a bitmap AA times larger and scale it down into hdc. */
static void draw_smooth(HDC hdc, int w, int h, void (*draw)(HDC, int, int, void *), void *arg)
{
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), w * AA, -h * AA, 1, 32, BI_RGB } };
    HDC big_dc = CreateCompatibleDC(hdc);
    DWORD *big, *out;
    HBITMAP bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&big, NULL, 0);
    HGDIOBJ old;
    int x, y, i, j;

    if (!bmp || !(out = malloc(w * h * sizeof(*out)))) goto done;
    old = SelectObject(big_dc, bmp);
    SelectObject(big_dc, GetStockObject(NULL_PEN));
    draw(big_dc, w * AA, h * AA, arg);
    GdiFlush();
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
        {
            int r = 0, g = 0, b = 0;
            for (j = 0; j < AA; j++)
                for (i = 0; i < AA; i++)
                {
                    DWORD c = big[(y * AA + j) * w * AA + x * AA + i];
                    r += (c >> 16) & 0xff;
                    g += (c >> 8) & 0xff;
                    b += c & 0xff;
                }
            out[y * w + x] = (r / (AA * AA) << 16) | (g / (AA * AA) << 8) | (b / (AA * AA));
        }
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    SetDIBitsToDevice(hdc, 0, 0, w, h, 0, 0, 0, h, out, &bi, DIB_RGB_COLORS);
    free(out);
    SelectObject(big_dc, old);
done:
    DeleteObject(bmp);
    DeleteDC(big_dc);
}

struct button_state { BOOL hot; COLORREF bg; };

/* Three dots over a slightly different background, stronger under the mouse. */
static void draw_button(HDC hdc, int w, int h, void *arg)
{
    const struct button_state *state = arg;
    COLORREF bg = state->bg;
    BOOL dark = GetRValue(bg) * 30 + GetGValue(bg) * 59 + GetBValue(bg) * 11 < 128 * 100;
    COLORREF fg = dark ? RGB(255, 255, 255) : RGB(0, 0, 0);
    int i;

    fill_box(hdc, mix(fg, bg, state->hot ? 25 : 12), 0, 0, w, h);
    for (i = -1; i <= 1; i++)
        fill_ellipse(hdc, mix(fg, bg, state->hot ? 100 : 80), w / 2 + i * w * 6 / BTN_W, h / 2, w * 3 / BTN_W / 2);
}

#define POP_BG RGB(42, 42, 46)
#define POP_ACCENT RGB(10, 100, 240)

static void draw_popup_shapes(HDC hdc, int w, int h, void *arg)
{
    int i, cur = current_theme_index(), dpi = current_dpi();
    int y0 = S(PAD + ROWS * CELL_H) * AA;

    (void)arg;
    fill_box(hdc, POP_BG, 0, 0, w, h);
    for (i = 0; i < (int)NUM_THEMES; i++)
    {
        int cx = S(PAD + i % COLS * CELL_W + CELL_W / 2) * AA;
        int cy = S(PAD + i / COLS * CELL_H + 26) * AA;

        fill_ellipse(hdc, i == cur ? POP_ACCENT : i == g_hot ? RGB(150, 150, 155) : RGB(85, 85, 90),
                     cx, cy, i == cur ? S(23) * AA : S(21) * AA);
        fill_ellipse(hdc, parse_rgb(themes[i].values[5]), cx, cy, S(20) * AA);
        if (i == cur) /* check mark badge */
        {
            POINT p[3] = { { -4, 0 }, { -1, 3 }, { 4, -3 } };
            HPEN pen = CreatePen(PS_SOLID, S(2) * AA, RGB(255, 255, 255));
            HGDIOBJ old;
            int j;
            cx += S(15) * AA;
            cy += S(15) * AA;
            fill_ellipse(hdc, POP_ACCENT, cx, cy, S(9) * AA);
            for (j = 0; j < 3; j++)
            {
                p[j].x = cx + S(p[j].x * 10) * AA / 10;
                p[j].y = cy + S(p[j].y * 10) * AA / 10;
            }
            old = SelectObject(hdc, pen);
            Polyline(hdc, p, 3);
            SelectObject(hdc, old);
            DeleteObject(pen);
        }
    }
    fill_box(hdc, RGB(70, 70, 75), S(PAD) * AA, y0, w - S(PAD) * AA, y0 + AA);
    for (i = 0; i < 2; i++) /* minus and plus */
    {
        int cx = i ? w - S(PAD + CELL_W / 2) * AA : S(PAD + CELL_W / 2) * AA;
        int cy = y0 + S(DPI_H / 2) * AA, len = S(5) * AA, half = S(2) * AA / 2;
        COLORREF fg = (i ? dpi >= DPI_MAX : dpi <= DPI_MIN) ? RGB(95, 95, 100) : RGB(235, 235, 235);

        fill_ellipse(hdc, fg, cx, cy, S(12) * AA);
        fill_ellipse(hdc, g_hot == HIT_MINUS + i ? RGB(80, 80, 86) : POP_BG, cx, cy, S(12) * AA - half);
        fill_box(hdc, fg, cx - len, cy - half / 2, cx + len, cy + half - half / 2);
        if (i) fill_box(hdc, fg, cx - half / 2, cy - len, cx + half - half / 2, cy + len);
    }
}

static HFONT popup_font(int size, int weight)
{
    NONCLIENTMETRICSW ncm = { sizeof(ncm) };
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    ncm.lfMessageFont.lfHeight = -S(size);
    ncm.lfMessageFont.lfWeight = weight;
    return CreateFontIndirectW(&ncm.lfMessageFont);
}

static void paint_popup(HDC hdc)
{
    HFONT small_font = popup_font(11, FW_NORMAL), font = popup_font(15, FW_SEMIBOLD);
    HGDIOBJ old = SelectObject(hdc, small_font);
    int i, y = PAD + ROWS * CELL_H;
    WCHAR buf[16];
    RECT r;

    draw_smooth(hdc, S(POP_W), S(POP_H), draw_popup_shapes, NULL);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(225, 225, 225));
    for (i = 0; i < (int)NUM_THEMES; i++)
    {
        SetRect(&r, S(PAD + i % COLS * CELL_W), S(PAD + i / COLS * CELL_H + 53),
                S(PAD + (i % COLS + 1) * CELL_W), S(PAD + (i / COLS + 1) * CELL_H));
        DrawTextW(hdc, themes[i].name, -1, &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }
    SetTextColor(hdc, RGB(170, 170, 175));
    SetRect(&r, 0, S(y + DPI_H), S(POP_W), S(y + DPI_H + HINT_H));
    DrawTextW(hdc, L"Programas antigos ficam nítidos ao reabrir", -1, &r,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, font);
    SetTextColor(hdc, RGB(235, 235, 235));
    wsprintfW(buf, L"%d%%", MulDiv(current_dpi(), 100, 96));
    SetRect(&r, 0, S(y), S(POP_W), S(y + DPI_H));
    DrawTextW(hdc, buf, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, old);
    DeleteObject(small_font);
    DeleteObject(font);
}

static int popup_hit(LPARAM l)
{
    int x = MulDiv((short)LOWORD(l), 96, g_dpi) - PAD, y = MulDiv((short)HIWORD(l), 96, g_dpi) - PAD;
    int i;

    if (x < 0 || y < 0 || x >= COLS * CELL_W) return HIT_NONE;
    if (y < ROWS * CELL_H)
    {
        i = y / CELL_H * COLS + x / CELL_W;
        return i < (int)NUM_THEMES ? i : HIT_NONE;
    }
    if (y >= ROWS * CELL_H + DPI_H) return HIT_NONE;
    if (x < CELL_W) return HIT_MINUS;
    return x >= (COLS - 1) * CELL_W ? HIT_PLUS : HIT_NONE;
}

static LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    int hit;

    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_popup(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        hit = popup_hit(l);
        if (hit != g_hot)
        {
            g_hot = hit;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_hot = HIT_NONE;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_LBUTTONUP:
        hit = popup_hit(l);
        if (hit == HIT_MINUS || hit == HIT_PLUS) step_dpi(hit == HIT_PLUS ? 1 : -1);
        else if (hit != HIT_NONE) apply_theme(&themes[hit]);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    case WM_KILLFOCUS:
        if (g_popup == hwnd) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_popup = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

static void toggle_popup(HWND btn)
{
    RECT rb;
    int i, x, y, w = S(POP_W), h = S(POP_H);
    MONITORINFO mi = { sizeof(mi) };

    if (g_popup)
    {
        DestroyWindow(g_popup);
        return;
    }
    for (i = 0; i < g_tracked_count && g_tracked[i].btn != btn; i++) ;
    if (i == g_tracked_count) return;
    GetWindowRect(btn, &rb);
    GetMonitorInfoW(MonitorFromWindow(g_tracked[i].target, MONITOR_DEFAULTTONEAREST), &mi);

    x = rb.right - w;
    y = rb.bottom + S(4);
    if (x + w > mi.rcMonitor.right) x = mi.rcMonitor.right - w;
    if (x < mi.rcMonitor.left) x = mi.rcMonitor.left;
    if (y + h > mi.rcMonitor.bottom) y = mi.rcMonitor.bottom - h;
    if (y < mi.rcMonitor.top) y = mi.rcMonitor.top;
    g_hot = HIT_NONE;
    g_popup = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"WineThemePopup",
                              L"WineThemePopup", WS_POPUP, x, y, w, h, NULL, NULL,
                              GetModuleHandleW(NULL), NULL);
    if (g_popup)
    {
        SetWindowRgn(g_popup, CreateRoundRectRgn(0, 0, w + 1, h + 1, S(16), S(16)), FALSE);
        ShowWindow(g_popup, SW_SHOW);
        SetForegroundWindow(g_popup);
        SetFocus(g_popup);
    }
}

static LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg)
    {
    case WM_TIMER:
        if (w == 1)
            scan_windows();
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

static LRESULT CALLBACK ButtonProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg)
    {
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        if (GetWindowLongPtrW(hwnd, GWLP_USERDATA)) return 0; /* already hot */
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, TRUE);
        TrackMouseEvent(&tme);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, FALSE);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        struct button_state state = { GetWindowLongPtrW(hwnd, GWLP_USERDATA) != 0, GetSysColor(COLOR_WINDOW) };
        RECT rc;
        int i;
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        for (i = 0; i < g_tracked_count; i++)
            if (g_tracked[i].btn == hwnd) state.bg = g_tracked[i].bg;
        GetClientRect(hwnd, &rc);
        draw_smooth(hdc, rc.right, rc.bottom, draw_button, &state);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEACTIVATE: /* the program keeps the focus */
        return MA_NOACTIVATE;
    case WM_LBUTTONUP: {
        int i;
        /* The window manager is about to activate an inactive program, which
         * would close the popup. Open it afterwards. */
        for (i = 0; i < g_tracked_count; i++)
            if (g_tracked[i].btn == hwnd && !g_popup && GetForegroundWindow() != g_tracked[i].target)
                return SetTimer(hwnd, 1, 300, NULL), 0;
        toggle_popup(hwnd);
        return 0;
    }
    case WM_TIMER:
        KillTimer(hwnd, 1);
        if (!g_popup) toggle_popup(hwnd);
        return 0;
    case WM_RBUTTONUP:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR cmd, int show)
{
    WNDCLASSW wc;
    HANDLE mutex;
    MSG msg;

    (void)hPrev; (void)show;

    if (!lstrcmpW(cmd, L"apply-dpi")) /* winebottle changed the registry */
    {
        apply_dpi();
        return 0;
    }

    mutex = CreateMutexW(NULL, TRUE, L"WineThemePicker");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;

    /* the positions given to the X server are in physical pixels */
    /* set on the thread, the HIGHDPIAWARE layer of winebottle overrides the process */
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    g_dpi = GetDpiForWindow(GetDesktopWindow());

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = ButtonProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_HAND);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"WineThemeButton";
    if (!RegisterClassW(&wc)) return 1;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = PopupProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"WineThemePopup";
    if (!RegisterClassW(&wc)) return 1;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = MainProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"WineThemeMain";
    if (!RegisterClassW(&wc)) return 1;

    g_main = CreateWindowExW(0, L"WineThemeMain", L"", 0,
                             0, 0, 0, 0, HWND_MESSAGE, NULL,
                             hInst, NULL);
    if (!g_main) return 1;
    SetTimer(g_main, 1, TRACK_MS, NULL);
    scan_windows();

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
