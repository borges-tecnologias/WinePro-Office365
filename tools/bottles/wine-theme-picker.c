/* wine-theme-picker: discreet in-window theme switcher for Wine apps.
 *
 * Each open top-level window gets a small pencil anchored to the
 * top-right corner of its client area (an overlay, so it follows the
 * window when it moves or resizes). Clicking the icon opens a palette
 * of themes; clicking a theme applies it immediately (system colors
 * + ThemeManager + WinRT flags), the same way winecfg / winebottle
 * do. Right-click an icon to exit.
 *
 * Built with MinGW (x86_64-w64-mingw32-gcc) by build-deb.sh and
 * installed next to wine as wine-theme-picker.exe. Single instance
 * per bottle (named mutex).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define NUM_COLORS 31
#define BTN_SIZE 20
#define AA 8            /* pencil supersampling */
#define EMPTY 0xff00ff  /* not a color of any theme */
#define TRACK_MS 150
#define POP_W 264
#define ROW_H 34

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
    HWND btn;    /* overlay icon window */
} Tracked;

static Tracked *g_tracked = NULL;
static int g_tracked_count = 0;
static int g_tracked_cap = 0;
static HWND g_main = NULL; /* hidden message window driving the scan timer */
static HWND g_popup = NULL;

static void render_button(HWND hwnd, BOOL hot);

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
    HKEY hkey;
    WCHAR buf[64];
    DWORD sz = sizeof(buf);
    DWORD active = 0;

    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", 0,
            KEY_QUERY_VALUE, &hkey))
        return -1;
    if (!RegQueryValueExW(hkey, L"ThemeActive", 0, NULL, (BYTE *)buf, &sz))
        active = buf[0] == '1';
    sz = sizeof(buf);
    if (active && !RegQueryValueExW(hkey, L"ColorName", 0, NULL, (BYTE *)buf, &sz))
    {
        if (!lstrcmpiW(buf, L"Blue")) return 0;  /* Aero Claro */
        if (!lstrcmpiW(buf, L"Black")) return 1; /* Aero Dark */
    }
    RegCloseKey(hkey);
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0,
            KEY_QUERY_VALUE, &hkey))
        return -1;
    {
        DWORD light = 1, lsz = sizeof(light);
        if (!RegQueryValueExW(hkey, L"AppsUseLightTheme", 0, NULL,
                              (BYTE *)&light, &lsz))
        {
            RegCloseKey(hkey);
            return light ? (int)NUM_THEMES - 1 : (int)NUM_THEMES - 2;
        }
    }
    RegCloseKey(hkey);
    return -1;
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

/* Anchor the icon to the top-right corner of the target's client
 * area, in screen coordinates. */
static void place_button_for(HWND btn, HWND target)
{
    RECT cr;
    POINT pt;

    if (!IsWindow(target) || IsIconic(target))
    {
        ShowWindow(btn, SW_HIDE);
        return;
    }
    if (!GetClientRect(target, &cr) ||
        cr.right - cr.left < BTN_SIZE + 12 || cr.bottom - cr.top < BTN_SIZE + 12)
    {
        ShowWindow(btn, SW_HIDE);
        return;
    }
    pt.x = cr.right - BTN_SIZE - 6;
    pt.y = 6;
    if (!ClientToScreen(target, &pt))
    {
        ShowWindow(btn, SW_HIDE);
        return;
    }
    SetWindowPos(btn, HWND_TOPMOST, pt.x, pt.y, BTN_SIZE, BTN_SIZE,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static void create_button_for(HWND target)
{
    HWND btn;

    if (g_tracked_count >= g_tracked_cap)
    {
        int ncap = g_tracked_cap ? g_tracked_cap * 2 : 8;
        Tracked *nt = realloc(g_tracked, ncap * sizeof(*nt));
        if (!nt)
            return;
        g_tracked = nt;
        g_tracked_cap = ncap;
    }
    btn = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
                          L"WineThemeButton", L"", WS_POPUP,
                          0, 0, BTN_SIZE, BTN_SIZE, NULL, NULL,
                          GetModuleHandleW(NULL), NULL);
    if (!btn)
        return;
    render_button(btn, FALSE);
    g_tracked[g_tracked_count].target = target;
    g_tracked[g_tracked_count].btn = btn;
    g_tracked_count++;
    place_button_for(btn, target);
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
        place_button_for(g_tracked[find_tracked(hwnd)].btn, hwnd);
    return TRUE;
}

static void scan_windows(void)
{
    static HWND last_active;
    HWND active = GetForegroundWindow();
    int i;

    /* Without a window manager, activating a program raises it above our
     * icons on the X11 side only. Mapping them again brings them back. */
    if (active != last_active && !is_own_window(active))
        for (i = 0; i < g_tracked_count; i++)
            ShowWindow(g_tracked[i].btn, SW_HIDE);
    last_active = active;

    EnumWindows(scan_enum, 0);
    /* Drop icons whose target window is gone. */
    for (i = g_tracked_count - 1; i >= 0; i--)
    {
        if (!IsWindow(g_tracked[i].target))
        {
            if (IsWindow(g_tracked[i].btn))
                DestroyWindow(g_tracked[i].btn);
            g_tracked[i] = g_tracked[g_tracked_count - 1];
            g_tracked_count--;
        }
    }
}

static COLORREF mix(COLORREF a, COLORREF b, int pct)
{
    return RGB((GetRValue(a) * pct + GetRValue(b) * (100 - pct)) / 100,
               (GetGValue(a) * pct + GetGValue(b) * (100 - pct)) / 100,
               (GetBValue(a) * pct + GetBValue(b) * (100 - pct)) / 100);
}

/* One slice of the pencil, from "from" to "to" along its axis (tip at
 * 0) and between the offsets lo/hi across it (0 is the axis), in
 * 1/100 pixels. h0/h1 scale the width at each end. */
static void pencil_slice(HDC hdc, COLORREF color, int from, int to,
                         int lo, int hi, int h0, int h1)
{
    const int at[4] = { from, from, to, to };
    const int off[4] = { lo * h0 / 100, hi * h0 / 100, hi * h1 / 100, lo * h1 / 100 };
    HBRUSH brush = CreateSolidBrush(color);
    POINT pt[4];
    int i;

    for (i = 0; i < 4; i++) /* tip bottom left, eraser top right */
    {
        pt[i].x = (300 + (at[i] + off[i]) * 71 / 100) * AA / 100;
        pt[i].y = (BTN_SIZE * 100 - 300 - (at[i] - off[i]) * 71 / 100) * AA / 100;
    }
    SelectObject(hdc, brush);
    SelectObject(hdc, GetStockObject(NULL_PEN));
    Polygon(hdc, pt, 4);
    SelectObject(hdc, GetStockObject(WHITE_BRUSH));
    DeleteObject(brush);
}

/* Draw the pencil AA times larger, then scale it down into a
 * per-pixel alpha layered window: smooth edges and no box around it.
 * It uses the theme's own colors, faded unless the mouse is over it. */
static void render_button(HWND hwnd, BOOL hot)
{
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), BTN_SIZE * AA, -BTN_SIZE * AA, 1, 32, BI_RGB } };
    COLORREF fg = GetSysColor(COLOR_WINDOWTEXT), bg = GetSysColor(COLOR_WINDOW);
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, hot ? 255 : 165, AC_SRC_ALPHA };
    SIZE size = { BTN_SIZE, BTN_SIZE };
    POINT origin = { 0, 0 };
    DWORD *big, *small_bits;
    HBITMAP big_bmp, small_bmp;
    HDC big_dc = CreateCompatibleDC(NULL), small_dc = CreateCompatibleDC(NULL);
    HGDIOBJ old_big, old_small;
    int x, y, i, j;

    big_bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&big, NULL, 0);
    bi.bmiHeader.biWidth = BTN_SIZE;
    bi.bmiHeader.biHeight = -BTN_SIZE;
    small_bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&small_bits, NULL, 0);
    if (!big_bmp || !small_bmp) goto done;
    old_big = SelectObject(big_dc, big_bmp);
    old_small = SelectObject(small_dc, small_bmp);

    for (i = 0; i < BTN_SIZE * BTN_SIZE * AA * AA; i++) big[i] = EMPTY;
    pencil_slice(big_dc, fg,               0,  240, -165, 165,   0,  45); /* lead */
    pencil_slice(big_dc, mix(fg, bg, 35), 240,  530, -165, 165,  45, 100); /* wood */
    pencil_slice(big_dc, mix(fg, bg, 90), 530, 1500, -165,   0, 100, 100); /* body, lit side */
    pencil_slice(big_dc, mix(fg, bg, 65), 530, 1500,    0, 165, 100, 100); /* body, shaded side */
    pencil_slice(big_dc, mix(fg, bg, 90), 1590, 1880, -165, 165, 100, 100); /* eraser */
    pencil_slice(big_dc, mix(fg, bg, 90), 1880, 1960, -165, 165, 100, 65);
    GdiFlush();

    for (y = 0; y < BTN_SIZE; y++)
        for (x = 0; x < BTN_SIZE; x++)
        {
            int r = 0, g = 0, b = 0, n = 0;
            for (j = 0; j < AA; j++)
                for (i = 0; i < AA; i++)
                {
                    DWORD c = big[(y * AA + j) * BTN_SIZE * AA + x * AA + i] & 0xffffff;
                    if (c == EMPTY) continue;
                    r += (c >> 16) & 0xff;
                    g += (c >> 8) & 0xff;
                    b += c & 0xff;
                    n++;
                }
            small_bits[y * BTN_SIZE + x] = ((DWORD)(n * 255 / (AA * AA)) << 24) |
                (r / (AA * AA) << 16) | (g / (AA * AA) << 8) | (b / (AA * AA));
        }
    UpdateLayeredWindow(hwnd, NULL, NULL, &size, small_dc, &origin, 0, &blend, ULW_ALPHA);
    SelectObject(big_dc, old_big);
    SelectObject(small_dc, old_small);
done:
    DeleteObject(big_bmp);
    DeleteObject(small_bmp);
    DeleteDC(big_dc);
    DeleteDC(small_dc);
}

static void paint_popup(HDC hdc)
{
    int i, cur = current_theme_index();
    HBRUSH bg = CreateSolidBrush(RGB(42, 42, 46));
    HFONT font = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, 0, 0, 0, 0, L"Tahoma");
    HBRUSH oldb;
    HFONT oldf;
    RECT r = { 0, 0, POP_W, (int)NUM_THEMES * ROW_H };

    oldb = SelectObject(hdc, bg);
    FillRect(hdc, &r, bg);
    SelectObject(hdc, GetStockObject(BLACK_PEN));
    oldf = SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    for (i = 0; i < (int)NUM_THEMES; i++)
    {
        HBRUSH sw = CreateSolidBrush(parse_rgb(themes[i].values[5])); /* Window */
        RECT sr = { 10, i * ROW_H + 6, 34, i * ROW_H + ROW_H - 6 };
        RECT tr = { 42, i * ROW_H + 6, POP_W - 10, i * ROW_H + ROW_H - 6 };
        SetTextColor(hdc, i == cur ? RGB(216, 180, 90) : RGB(235, 235, 235));
        FillRect(hdc, &sr, sw);
        DrawTextW(hdc, themes[i].name, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DeleteObject(sw);
    }
    SelectObject(hdc, oldf);
    SelectObject(hdc, oldb);
    DeleteObject(bg);
    DeleteObject(font);
}

static LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg)
    {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_popup(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONUP: {
        int row = HIWORD(l) / ROW_H;
        if (row >= 0 && row < (int)NUM_THEMES)
        {
            apply_theme(&themes[row]);
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_KILLFOCUS:
        if (g_popup == hwnd) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_popup = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

static void toggle_popup(HWND anchor)
{
    RECT rb;
    int sx, sy, x, y, h;

    if (g_popup)
    {
        DestroyWindow(g_popup);
        return;
    }
    GetWindowRect(anchor, &rb);
    sx = GetSystemMetrics(SM_CXSCREEN);
    sy = GetSystemMetrics(SM_CYSCREEN);
    h = (int)NUM_THEMES * ROW_H;
    x = rb.right - POP_W;
    if (x < 4) x = 4;
    if (x + POP_W > sx - 4) x = sx - POP_W - 4;
    y = rb.bottom + 4;
    if (y + h > sy - 4)
        y = rb.top - h - 4;
    if (y < 4) y = 4;
    g_popup = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"WineThemePopup",
                              L"", WS_POPUP | WS_BORDER, x, y, POP_W,
                              h, anchor, NULL,
                              GetModuleHandleW(NULL), NULL);
    if (g_popup)
    {
        ShowWindow(g_popup, SW_SHOW);
        SetFocus(g_popup);
        InvalidateRect(g_popup, NULL, TRUE);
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
        render_button(hwnd, TRUE);
        return 0;
    }
    case WM_MOUSELEAVE:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, FALSE);
        render_button(hwnd, FALSE);
        return 0;
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        render_button(hwnd, GetWindowLongPtrW(hwnd, GWLP_USERDATA) != 0);
        return 0;
    case WM_LBUTTONUP:
        toggle_popup(hwnd);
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

    (void)hPrev; (void)cmd; (void)show;

    mutex = CreateMutexW(NULL, TRUE, L"WineThemePicker");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;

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
