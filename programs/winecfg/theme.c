/*
 * Desktop Integration
 * - Theme configuration code
 * - User Shell Folder mapping
 *
 * Copyright (c) 2005 by Frank Richter
 * Copyright (c) 2006 by Michael Jung
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 *
 */

#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>

#define COBJMACROS

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <tmschema.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wine/debug.h>

#include "resource.h"
#include "winecfg.h"

WINE_DEFAULT_DEBUG_CHANNEL(winecfg);

/* UXTHEME functions not in the headers */

typedef struct tagTHEMENAMES
{
    WCHAR szName[MAX_PATH+1];
    WCHAR szDisplayName[MAX_PATH+1];
    WCHAR szTooltip[MAX_PATH+1];
} THEMENAMES, *PTHEMENAMES;

typedef void* HTHEMEFILE;
typedef BOOL (CALLBACK *EnumThemeProc)(LPVOID lpReserved, 
				       LPCWSTR pszThemeFileName,
                                       LPCWSTR pszThemeName, 
				       LPCWSTR pszToolTip, LPVOID lpReserved2,
                                       LPVOID lpData);

HRESULT WINAPI EnumThemeColors (LPCWSTR pszThemeFileName, LPWSTR pszSizeName,
				DWORD dwColorNum, PTHEMENAMES pszColorNames);
HRESULT WINAPI EnumThemeSizes (LPCWSTR pszThemeFileName, LPWSTR pszColorName,
			       DWORD dwSizeNum, PTHEMENAMES pszSizeNames);
HRESULT WINAPI ApplyTheme (HTHEMEFILE hThemeFile, char* unknown, HWND hWnd);
HRESULT WINAPI OpenThemeFile (LPCWSTR pszThemeFileName, LPCWSTR pszColorName,
			      LPCWSTR pszSizeName, HTHEMEFILE* hThemeFile,
			      DWORD unknown);
HRESULT WINAPI CloseThemeFile (HTHEMEFILE hThemeFile);
HRESULT WINAPI EnumThemes (LPCWSTR pszThemePath, EnumThemeProc callback,
                           LPVOID lpData);

static void refresh_sysparams(HWND hDlg);
static void on_sysparam_change(HWND hDlg);

/* A struct to keep both the internal and "fancy" name of a color or size */
typedef struct
{
  WCHAR* name;
  WCHAR* fancyName;
} ThemeColorOrSize;

/* wrapper around DSA that also keeps an item count */
typedef struct
{
  HDSA dsa;
  int count;
} WrappedDsa;

/* Some helper functions to deal with ThemeColorOrSize structs in WrappedDSAs */

static void color_or_size_dsa_add (WrappedDsa* wdsa, const WCHAR* name,
				   const WCHAR* fancyName)
{
    ThemeColorOrSize item;

    item.name = wcsdup (name);
    item.fancyName = wcsdup (fancyName);

    DSA_InsertItem (wdsa->dsa, wdsa->count, &item);
    wdsa->count++;
}

static int CALLBACK dsa_destroy_callback (LPVOID p, LPVOID pData)
{
    ThemeColorOrSize* item = p;
    free (item->name);
    free (item->fancyName);
    return 1;
}

static void free_color_or_size_dsa (WrappedDsa* wdsa)
{
    DSA_DestroyCallback (wdsa->dsa, dsa_destroy_callback, NULL);
}

static void create_color_or_size_dsa (WrappedDsa* wdsa)
{
    wdsa->dsa = DSA_Create (sizeof (ThemeColorOrSize), 1);
    wdsa->count = 0;
}

static ThemeColorOrSize* color_or_size_dsa_get (WrappedDsa* wdsa, int index)
{
    return DSA_GetItemPtr (wdsa->dsa, index);
}

static int color_or_size_dsa_find (WrappedDsa* wdsa, const WCHAR* name)
{
    int i = 0;
    for (; i < wdsa->count; i++)
    {
	ThemeColorOrSize* item = color_or_size_dsa_get (wdsa, i);
	if (lstrcmpiW (item->name, name) == 0) break;
    }
    return i;
}

/* A theme file, contains file name, display name, color and size scheme names */
typedef struct
{
    WCHAR* themeFileName;
    WCHAR* fancyName;
    WrappedDsa colors;
    WrappedDsa sizes;
} ThemeFile;

static HDSA themeFiles = NULL;
static int themeFilesCount = 0;

static int CALLBACK theme_dsa_destroy_callback (LPVOID p, LPVOID pData)
{
    ThemeFile* item = p;
    free (item->themeFileName);
    free (item->fancyName);
    free_color_or_size_dsa (&item->colors);
    free_color_or_size_dsa (&item->sizes);
    return 1;
}

/* Free memory occupied by the theme list */
static void free_theme_files(void)
{
    if (themeFiles == NULL) return;
      
    DSA_DestroyCallback (themeFiles , theme_dsa_destroy_callback, NULL);
    themeFiles = NULL;
    themeFilesCount = 0;
}

typedef HRESULT (WINAPI * EnumTheme) (LPCWSTR, LPWSTR, DWORD, PTHEMENAMES);

/* fill a string list with either colors or sizes of a theme */
static void fill_theme_string_array (const WCHAR* filename, 
				     WrappedDsa* wdsa,
				     EnumTheme enumTheme)
{
    DWORD index = 0;
    THEMENAMES names;

    WINE_TRACE ("%s %p %p\n", wine_dbgstr_w (filename), wdsa, enumTheme);

    while (SUCCEEDED (enumTheme (filename, NULL, index++, &names)))
    {
	WINE_TRACE ("%s: %s\n", wine_dbgstr_w (names.szName), 
            wine_dbgstr_w (names.szDisplayName));
	color_or_size_dsa_add (wdsa, names.szName, names.szDisplayName);
    }
}

/* Theme enumeration callback, adds theme to theme list */
static BOOL CALLBACK myEnumThemeProc (LPVOID lpReserved, 
				      LPCWSTR pszThemeFileName,
				      LPCWSTR pszThemeName, 
				      LPCWSTR pszToolTip, 
				      LPVOID lpReserved2, LPVOID lpData)
{
    ThemeFile newEntry;

    /* fill size/color lists */
    create_color_or_size_dsa (&newEntry.colors);
    fill_theme_string_array (pszThemeFileName, &newEntry.colors, EnumThemeColors);
    create_color_or_size_dsa (&newEntry.sizes);
    fill_theme_string_array (pszThemeFileName, &newEntry.sizes, EnumThemeSizes);

    newEntry.themeFileName = wcsdup (pszThemeFileName);
    newEntry.fancyName = wcsdup (pszThemeName);

    /*list_add_tail (&themeFiles, &newEntry->entry);*/
    DSA_InsertItem (themeFiles, themeFilesCount, &newEntry);
    themeFilesCount++;

    return TRUE;
}

/* Palette-only themes: no .msstyles file, just a set of system colors
 * (in COLOR_* index order, matching dark_winrt_colors). They apply with
 * the theme deactivated (ThemeActive=0), like "Sem tema", but with a
 * fixed palette instead of following the WinRT combo. */
typedef struct
{
    const WCHAR *fancyName;
    BOOL dark;
    const WCHAR *values[31];
} PaletteTheme;

static const PaletteTheme palette_themes[] =
{
    { L"Claro", FALSE,
      { L"212 208 200", L"58 110 165", L"10 36 106", L"128 128 128",
        L"212 208 200", L"255 255 255", L"0 0 0", L"0 0 0", L"0 0 0",
        L"255 255 255", L"212 208 200", L"212 208 200", L"128 128 128",
        L"10 36 106", L"255 255 255", L"212 208 200", L"128 128 128",
        L"128 128 128", L"0 0 0", L"212 208 200", L"255 255 255",
        L"64 64 64", L"212 208 200", L"0 0 0", L"255 255 225",
        L"181 181 181", L"0 0 200", L"166 202 240", L"192 192 192",
        L"10 36 106", L"212 208 200" } },
    { L"Sépia", FALSE,
      { L"235 228 210", L"120 95 60", L"140 105 55", L"180 165 140",
        L"250 246 235", L"255 251 240", L"90 70 40", L"40 30 20",
        L"40 30 20", L"255 255 255", L"235 228 210", L"235 228 210",
        L"180 165 140", L"140 105 55", L"255 255 255", L"235 228 210",
        L"170 155 130", L"140 130 110", L"40 30 20", L"250 246 235",
        L"255 255 255", L"110 95 70", L"235 228 210", L"40 30 20",
        L"255 255 225", L"220 210 190", L"120 80 30", L"190 150 90",
        L"210 195 170", L"140 105 55", L"250 246 235" } },
    { L"Escuro (Cinza)", TRUE,
      { L"53 53 56", L"30 30 32", L"60 60 64", L"45 45 48",
        L"39 39 39", L"45 45 48", L"20 20 22", L"232 232 232",
        L"232 232 232", L"232 232 232", L"53 53 56", L"45 45 48",
        L"30 30 32", L"65 65 65", L"255 255 255", L"53 53 56",
        L"30 30 32", L"160 160 160", L"232 232 232", L"160 160 160",
        L"75 75 80", L"20 20 22", L"75 75 80", L"232 232 232",
        L"45 45 48", L"53 53 56", L"65 65 65", L"60 60 64",
        L"45 45 48", L"65 65 65", L"39 39 39" } },
    { L"Preto", TRUE,
      { L"24 24 26", L"12 12 14", L"38 38 42", L"24 24 26",
        L"18 18 20", L"22 22 24", L"8 8 10", L"240 240 240",
        L"240 240 240", L"240 240 240", L"24 24 26", L"24 24 26",
        L"12 12 14", L"55 55 60", L"255 255 255", L"24 24 26",
        L"12 12 14", L"150 150 150", L"240 240 240", L"150 150 150",
        L"70 70 75", L"8 8 10", L"70 70 75", L"240 240 240",
        L"22 22 24", L"24 24 26", L"55 55 60", L"38 38 42",
        L"24 24 26", L"55 55 60", L"18 18 20" } },
    { L"Azul Noturno", TRUE,
      { L"38 52 76", L"16 26 44", L"52 84 140", L"32 46 70",
        L"26 38 60", L"32 46 70", L"12 20 36", L"230 238 248",
        L"230 238 248", L"255 255 255", L"38 52 76", L"32 46 70",
        L"16 26 44", L"70 110 180", L"255 255 255", L"38 52 76",
        L"20 30 48", L"150 165 190", L"230 238 248", L"150 165 190",
        L"85 115 165", L"12 20 36", L"85 115 165", L"230 238 248",
        L"32 46 70", L"38 52 76", L"70 110 180", L"52 84 140",
        L"32 46 70", L"70 110 180", L"26 38 60" } },
    { L"Verde Noturno", TRUE,
      { L"36 56 44", L"14 28 20", L"48 92 62", L"30 50 38",
        L"24 42 32", L"30 50 38", L"10 22 16", L"232 242 235",
        L"232 242 235", L"255 255 255", L"36 56 44", L"30 50 38",
        L"14 28 20", L"62 120 80", L"255 255 255", L"36 56 44",
        L"18 32 24", L"150 175 158", L"232 242 235", L"150 175 158",
        L"80 140 95", L"10 22 16", L"80 140 95", L"232 242 235",
        L"30 50 38", L"36 56 44", L"62 120 80", L"48 92 62",
        L"30 50 38", L"62 120 80", L"24 42 32" } },
    { L"Roxo Noturno", TRUE,
      { L"52 40 76", L"22 16 38", L"92 64 150", L"44 32 68",
        L"36 26 58", L"44 32 68", L"14 10 26", L"240 234 250",
        L"240 234 250", L"255 255 255", L"52 40 76", L"44 32 68",
        L"22 16 38", L"120 85 200", L"255 255 255", L"52 40 76",
        L"26 18 44", L"168 152 190", L"240 234 250", L"168 152 190",
        L"140 110 200", L"14 10 26", L"140 110 200", L"240 234 250",
        L"44 32 68", L"52 40 76", L"120 85 200", L"92 64 150",
        L"44 32 68", L"120 85 200", L"36 26 58" } },
};

static BOOL is_palette_theme_entry(const ThemeFile *theme)
{
    return theme && theme->themeFileName && theme->themeFileName[0] == '\0';
}

static const PaletteTheme *find_palette_theme(const WCHAR *fancyName)
{
    size_t i;
    for (i = 0; i < ARRAY_SIZE(palette_themes); i++)
        if (!lstrcmpiW (palette_themes[i].fancyName, fancyName))
            return &palette_themes[i];
    return NULL;
}

/* Scan for themes */
static void scan_theme_files(void)
{
    WCHAR themesPath[MAX_PATH];

    free_theme_files();

    if (FAILED (SHGetFolderPathW (NULL, CSIDL_RESOURCES, NULL, 
        SHGFP_TYPE_CURRENT, themesPath))) return;

    themeFiles = DSA_Create (sizeof (ThemeFile), 1);
    lstrcatW (themesPath, L"\\Themes");

    EnumThemes (themesPath, myEnumThemeProc, 0);

    /* The Aero theme file carries a dark "Black" color variant, but
     * EnumThemes only reports the theme once (DisplayName = Aero), so
     * expose it as its own entry, "Aero Dark", with just that color. */
    {
        int i;
        for (i = 0; i < themeFilesCount; i++)
        {
            ThemeFile* item = DSA_GetItemPtr (themeFiles, i);
            ThemeFile newEntry;

            if (lstrcmpiW (PathFindFileNameW (item->themeFileName), L"aero.msstyles") != 0)
                continue;
            if (color_or_size_dsa_find (&item->colors, L"Black") >= item->colors.count)
                continue;

            create_color_or_size_dsa (&newEntry.colors);
            color_or_size_dsa_add (&newEntry.colors, L"Black", L"Black");
            create_color_or_size_dsa (&newEntry.sizes);
            if (color_or_size_dsa_find (&item->sizes, L"NormalSize") < item->sizes.count)
                color_or_size_dsa_add (&newEntry.sizes, L"NormalSize", L"Normal");
            else
                color_or_size_dsa_add (&newEntry.sizes, L"NormalSize", L"NormalSize");

            newEntry.themeFileName = wcsdup (item->themeFileName);
            newEntry.fancyName = wcsdup (L"Aero Dark");
            DSA_InsertItem (themeFiles, themeFilesCount, &newEntry);
            themeFilesCount++;
            break;
        }
    }

    /* Palette-only themes below the Aero entries: empty themeFileName
     * marks them as synthetic (no .msstyles file to open). */
    {
        size_t p;
        for (p = 0; p < ARRAY_SIZE(palette_themes); p++)
        {
            ThemeFile newEntry;
            create_color_or_size_dsa (&newEntry.colors);
            create_color_or_size_dsa (&newEntry.sizes);
            newEntry.themeFileName = wcsdup (L"");
            newEntry.fancyName = wcsdup (palette_themes[p].fancyName);
            DSA_InsertItem (themeFiles, themeFilesCount, &newEntry);
            themeFilesCount++;
        }
    }
}

/* fill the color & size combo boxes for a given theme */
static void fill_color_size_combos (ThemeFile* theme, HWND comboColor, 
                                    HWND comboSize)
{
    int i;

    SendMessageW (comboColor, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < theme->colors.count; i++)
    {
	ThemeColorOrSize* item = color_or_size_dsa_get (&theme->colors, i);
	SendMessageW (comboColor, CB_ADDSTRING, 0, (LPARAM)item->fancyName);
    }

    SendMessageW (comboSize, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < theme->sizes.count; i++)
    {
	ThemeColorOrSize* item = color_or_size_dsa_get (&theme->sizes, i);
	SendMessageW (comboSize, CB_ADDSTRING, 0, (LPARAM)item->fancyName);
    }
}

/* Select the item of a combo box that matches a theme's color and size 
 * scheme. */
static void select_color_and_size (ThemeFile* theme, 
			    const WCHAR* colorName, HWND comboColor, 
			    const WCHAR* sizeName, HWND comboSize)
{
    int color = color_or_size_dsa_find (&theme->colors, colorName);
    int size = color_or_size_dsa_find (&theme->sizes, sizeName);

    /* An unknown name must not leave the combo boxes without a selection */
    SendMessageW (comboColor, CB_SETCURSEL, color < theme->colors.count ? color : 0, 0);
    SendMessageW (comboSize, CB_SETCURSEL, size < theme->sizes.count ? size : 0, 0);
}

/* "Aero Claro" and "Aero Dark" are the same file: only the color tells which one is active */
static BOOL is_other_aero_variant (const ThemeFile *theme, const WCHAR *currentColor)
{
    return !lstrcmpiW (PathFindFileNameW (theme->themeFileName), L"aero.msstyles") &&
           !lstrcmpiW (theme->fancyName, L"Aero Dark") != !lstrcmpiW (currentColor, L"Black");
}

/* Fill theme, color and sizes combo boxes with the know themes and select
 * the entries matching the currently active theme. */
static BOOL fill_theme_list (HWND comboTheme, HWND comboColor, HWND comboSize)
{
    WCHAR textNoTheme[256];
    int themeIndex = 0;
    BOOL ret = TRUE;
    int i;
    WCHAR currentTheme[MAX_PATH];
    WCHAR currentColor[MAX_PATH];
    WCHAR currentSize[MAX_PATH];
    ThemeFile* theme = NULL;

    LoadStringW(GetModuleHandleW(NULL), IDS_NOTHEME, textNoTheme, ARRAY_SIZE(textNoTheme));

    SendMessageW (comboTheme, CB_RESETCONTENT, 0, 0);
    SendMessageW (comboTheme, CB_ADDSTRING, 0, (LPARAM)textNoTheme);

    for (i = 0; i < themeFilesCount; i++)
    {
        ThemeFile* item = DSA_GetItemPtr (themeFiles, i);
	SendMessageW (comboTheme, CB_ADDSTRING, 0, 
	    (LPARAM)item->fancyName);
    }

    if (IsThemeActive() && SUCCEEDED(GetCurrentThemeName(currentTheme, ARRAY_SIZE(currentTheme),
                currentColor, ARRAY_SIZE(currentColor), currentSize, ARRAY_SIZE(currentSize))))
    {
	/* Determine the index of the currently active theme. */
	BOOL found = FALSE;
	if (!lstrcmpiW (currentColor, L"Black"))
	{
	    /* Aero in its Black color variant: prefer the "Aero Dark" entry. */
	    for (i = 0; i < themeFilesCount; i++)
	    {
		theme = DSA_GetItemPtr (themeFiles, i);
		if (!lstrcmpiW (theme->fancyName, L"Aero Dark") &&
		    lstrcmpiW (theme->themeFileName, currentTheme) == 0)
		{
		    found = TRUE;
		    themeIndex = i+1;
		    break;
		}
	    }
	}
	if (!found)
	{
	    for (i = 0; i < themeFilesCount; i++)
	    {
		theme = DSA_GetItemPtr (themeFiles, i);
		if (lstrcmpiW (theme->themeFileName, currentTheme) == 0)
		{
		    found = TRUE;
		    themeIndex = i+1;
		    break;
		}
	    }
	}
	if (!found)
	{
	    /* Current theme not found?... add to the list, then... */
	    WINE_TRACE("Theme %s not in list of enumerated themes\n",
		wine_dbgstr_w (currentTheme));
	    myEnumThemeProc (NULL, currentTheme, currentTheme, 
		currentTheme, NULL, NULL);
	    themeIndex = themeFilesCount;
            theme = DSA_GetItemPtr (themeFiles, themeFilesCount-1);
	}
	fill_color_size_combos (theme, comboColor, comboSize);
	select_color_and_size (theme, currentColor, comboColor,
	    currentSize, comboSize);
    }
    else
    {
	/* No theme selected */
	ret = FALSE;
    }

    SendMessageW (comboTheme, CB_SETCURSEL, themeIndex, 0);
    return ret;
}

/* Update the color & size combo boxes when the selection of the theme
 * combo changed. Selects the current color and size scheme if the theme
 * is currently active, otherwise the first color and size. */
static BOOL update_color_and_size (int themeIndex, HWND comboColor, 
				   HWND comboSize)
{
    if (themeIndex == 0)
    {
	return FALSE;
    }
    else
    {
	WCHAR currentTheme[MAX_PATH];
	WCHAR currentColor[MAX_PATH];
	WCHAR currentSize[MAX_PATH];
	ThemeFile* theme = DSA_GetItemPtr (themeFiles, themeIndex - 1);

	/* Palette-only themes have no color/size schemes. */
	if (is_palette_theme_entry (theme))
	    return FALSE;

	fill_color_size_combos (theme, comboColor, comboSize);

        if ((SUCCEEDED(GetCurrentThemeName (currentTheme, ARRAY_SIZE(currentTheme),
            currentColor, ARRAY_SIZE(currentColor), currentSize, ARRAY_SIZE(currentSize))))
	    && (lstrcmpiW (currentTheme, theme->themeFileName) == 0)
	    && !is_other_aero_variant (theme, currentColor))
	{
	    select_color_and_size (theme, currentColor, comboColor,
		currentSize, comboSize);
	}
	else
	{
	    SendMessageW (comboColor, CB_SETCURSEL, 0, 0);
	    SendMessageW (comboSize, CB_SETCURSEL, 0, 0);
	}
    }
    return TRUE;
}

/* Apply a theme from a given theme, color and size combo box item index. */
static void do_apply_theme (HWND dialog, int themeIndex, int colorIndex, int sizeIndex)
{
    static char b[] = "\0";

    if (themeIndex == 0)
    {
	/* no theme */
	ApplyTheme (NULL, b, NULL);
    }
    else
    {
        ThemeFile* theme = DSA_GetItemPtr (themeFiles, themeIndex-1);
	const WCHAR* themeFileName = theme->themeFileName;
	const WCHAR* colorName = NULL;
	const WCHAR* sizeName = NULL;
	HTHEMEFILE hTheme;
	ThemeColorOrSize* item;
    
	item = color_or_size_dsa_get (&theme->colors, colorIndex);
	colorName = item->name;
	
	item = color_or_size_dsa_get (&theme->sizes, sizeIndex);
	sizeName = item->name;
	
	if (SUCCEEDED (OpenThemeFile (themeFileName, colorName, sizeName,
	    &hTheme, 0)))
	{
	    ApplyTheme (hTheme, b, NULL);
	    CloseThemeFile (hTheme);
	}
	else
	{
	    ApplyTheme (NULL, b, NULL);
	}
    }

    refresh_sysparams(dialog);
}

/* True when the selected theme entry is "Aero Dark", or Aero with
 * its Black color chosen manually. */
static BOOL is_aero_dark_selection(int themeIndex, int colorIndex)
{
    ThemeFile* theme;

    if (themeIndex <= 0) return FALSE;
    theme = DSA_GetItemPtr (themeFiles, themeIndex - 1);
    if (!lstrcmpiW (theme->fancyName, L"Aero Dark")) return TRUE;
    if (colorIndex >= 0 && colorIndex < theme->colors.count)
    {
        ThemeColorOrSize* color = color_or_size_dsa_get (&theme->colors, colorIndex);
        if (!lstrcmpiW (color->name, L"Black")) return TRUE;
    }
    return FALSE;
}

static BOOL updating_ui;
static BOOL theme_dirty;

static void enable_size_and_color_controls (HWND dialog, BOOL enable)
{
    EnableWindow (GetDlgItem (dialog, IDC_THEME_COLORCOMBO), enable);
    EnableWindow (GetDlgItem (dialog, IDC_THEME_COLORTEXT), enable);
    EnableWindow (GetDlgItem (dialog, IDC_THEME_SIZECOMBO), enable);
    EnableWindow (GetDlgItem (dialog, IDC_THEME_SIZETEXT), enable);
}

static DWORD get_app_theme(void)
{
    DWORD ret = 0, len = sizeof(ret), type;
    HKEY hkey;

    if (RegOpenKeyExW( HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_QUERY_VALUE, &hkey ))
        return 1;
    if (RegQueryValueExW( hkey, L"AppsUseLightTheme", NULL, &type, (BYTE *)&ret, &len ) || type != REG_DWORD)
        ret = 1;

    RegCloseKey( hkey );
    return ret;
}
  
static void init_dialog (HWND dialog)
{
    DWORD apps_use_light_theme;
    WCHAR apps_theme_str[256];

    static const struct
    {
        int id;
        DWORD value;
    }
    app_themes[] =
    {
        { IDC_THEME_APPCOMBO_LIGHT, 1 },
        { IDC_THEME_APPCOMBO_DARK,  0 },
    };

    SendDlgItemMessageW( dialog, IDC_THEME_APPCOMBO, CB_RESETCONTENT, 0, 0 );

    LoadStringW( GetModuleHandleW(NULL), app_themes[0].id, apps_theme_str, ARRAY_SIZE(apps_theme_str) );
    SendDlgItemMessageW( dialog, IDC_THEME_APPCOMBO, CB_ADDSTRING, 0, (LPARAM)apps_theme_str );
    LoadStringW( GetModuleHandleW(NULL), app_themes[1].id, apps_theme_str, ARRAY_SIZE(apps_theme_str) );
    SendDlgItemMessageW( dialog, IDC_THEME_APPCOMBO, CB_ADDSTRING, 0, (LPARAM)apps_theme_str );

    apps_use_light_theme = get_app_theme();
    SendDlgItemMessageW( dialog, IDC_THEME_APPCOMBO, CB_SETCURSEL, app_themes[apps_use_light_theme].value, 0 );

    SendDlgItemMessageW( dialog, IDC_SYSPARAM_SIZE_UD, UDM_SETBUDDY, (WPARAM)GetDlgItem(dialog, IDC_SYSPARAM_SIZE), 0 );
}

static void update_dialog (HWND dialog)
{
    updating_ui = TRUE;
    
    scan_theme_files();
    if (!fill_theme_list (GetDlgItem (dialog, IDC_THEME_THEMECOMBO),
        GetDlgItem (dialog, IDC_THEME_COLORCOMBO),
        GetDlgItem (dialog, IDC_THEME_SIZECOMBO)))
    {
        SendMessageW (GetDlgItem (dialog, IDC_THEME_COLORCOMBO), CB_SETCURSEL, (WPARAM)-1, 0);
        SendMessageW (GetDlgItem (dialog, IDC_THEME_SIZECOMBO), CB_SETCURSEL, (WPARAM)-1, 0);
        enable_size_and_color_controls (dialog, FALSE);
    }
    else
    {
        enable_size_and_color_controls (dialog, TRUE);
    }
    theme_dirty = FALSE;

    SendDlgItemMessageW(dialog, IDC_SYSPARAM_SIZE_UD, UDM_SETRANGE, 0, MAKELONG(100, 8));

    updating_ui = FALSE;
}

static void on_theme_changed(HWND dialog, BOOL theme_selected) {
    int index;

    index = SendMessageW (GetDlgItem (dialog, IDC_THEME_THEMECOMBO), CB_GETCURSEL, 0, 0);
    if (!update_color_and_size (index, GetDlgItem (dialog, IDC_THEME_COLORCOMBO),
        GetDlgItem (dialog, IDC_THEME_SIZECOMBO)))
    {
        SendMessageW (GetDlgItem (dialog, IDC_THEME_COLORCOMBO), CB_SETCURSEL, -1, 0);
        SendMessageW (GetDlgItem (dialog, IDC_THEME_SIZECOMBO), CB_SETCURSEL, -1, 0);
        enable_size_and_color_controls (dialog, FALSE);
    }
    else
    {
        enable_size_and_color_controls (dialog, TRUE);
    }

    /* Aero Dark is a dark theme: keep the WinRT combo on Dark so the
     * flags below (and apply_theme) agree with the theme choice. */
    if (is_aero_dark_selection(index,
            SendMessageW (GetDlgItem (dialog, IDC_THEME_COLORCOMBO), CB_GETCURSEL, 0, 0)))
        SendMessageW (GetDlgItem (dialog, IDC_THEME_APPCOMBO), CB_SETCURSEL, 1, 0);
    /* Likewise, choosing a light Aero with the combo on Dark would disable Aero. */
    else if (theme_selected && index > 0)
    {
        ThemeFile* theme = DSA_GetItemPtr (themeFiles, index - 1);
        if (!lstrcmpiW (PathFindFileNameW (theme->themeFileName), L"aero.msstyles"))
            SendMessageW (GetDlgItem (dialog, IDC_THEME_APPCOMBO), CB_SETCURSEL, 0, 0);
    }

    /* Palette-only themes fix the WinRT combo to their own brightness. */
    if (index > 0)
    {
        ThemeFile* theme = DSA_GetItemPtr (themeFiles, index - 1);
        const PaletteTheme *palette;
        if (is_palette_theme_entry (theme) &&
            (palette = find_palette_theme (theme->fancyName)) != NULL)
            SendMessageW (GetDlgItem (dialog, IDC_THEME_APPCOMBO),
                          CB_SETCURSEL, palette->dark ? 1 : 0, 0);
    }

    index = SendMessageW (GetDlgItem (dialog, IDC_THEME_APPCOMBO), CB_GETCURSEL, 0, 0);
    set_reg_key_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      L"AppsUseLightTheme", !index);
    set_reg_key_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      L"SystemUsesLightTheme", !index);

    theme_dirty = TRUE;
}

/*
 * WinRT theme (Dark/Light) is not just AppsUseLightTheme: Wine has no
 * dark-mode rendering for classic controls, they draw from
 * Control Panel\Colors, and an active .msstyles theme overwrites those
 * colors on load. Turning Dark off/on through the flag alone therefore
 * leaves classic controls white while dark-aware programs go dark.
 * Keep the same palettes winebottle uses: Dark disables the Aero theme
 * and writes a dark gray palette; Light enables Aero and writes the
 * light palette. Entries are in COLOR_* index order (see
 * SysColorsNames in dlls/uxtheme/system.c).
 */
struct winrt_color
{
    const WCHAR *name;
    const WCHAR *value;
};

static const struct winrt_color dark_winrt_colors[] =
{
    { L"Scrollbar",            L"53 53 56"  },
    { L"Background",           L"30 30 32"  },
    { L"ActiveTitle",          L"60 60 64"  },
    { L"InactiveTitle",        L"45 45 48"  },
    { L"Menu",                 L"39 39 39"  },
    { L"Window",               L"45 45 48"  },
    { L"WindowFrame",          L"20 20 22"  },
    { L"MenuText",             L"232 232 232" },
    { L"WindowText",           L"232 232 232" },
    { L"TitleText",            L"232 232 232" },
    { L"ActiveBorder",         L"53 53 56"  },
    { L"InactiveBorder",       L"45 45 48"  },
    { L"AppWorkSpace",         L"30 30 32"  },
    { L"Hilight",              L"65 65 65"  },
    { L"HilightText",          L"255 255 255" },
    { L"ButtonFace",           L"53 53 56"  },
    { L"ButtonShadow",         L"30 30 32"  },
    { L"GrayText",             L"160 160 160" },
    { L"ButtonText",           L"232 232 232" },
    { L"InactiveTitleText",    L"160 160 160" },
    { L"ButtonHilight",        L"75 75 80"  },
    { L"ButtonDkShadow",       L"20 20 22"  },
    { L"ButtonLight",          L"75 75 80"  },
    { L"InfoText",             L"232 232 232" },
    { L"InfoWindow",           L"45 45 48"  },
    { L"ButtonAlternateFace",  L"53 53 56"  },
    { L"HotTrackingColor",     L"65 65 65"  },
    { L"GradientActiveTitle",  L"60 60 64"  },
    { L"GradientInactiveTitle", L"45 45 48" },
    { L"MenuHilight",          L"65 65 65"  },
    { L"MenuBar",              L"39 39 39"  },
};

static const struct winrt_color light_winrt_colors[] =
{
    { L"Scrollbar",            L"212 208 200" },
    { L"Background",           L"58 110 165"  },
    { L"ActiveTitle",          L"10 36 106"   },
    { L"InactiveTitle",        L"128 128 128" },
    { L"Menu",                 L"212 208 200" },
    { L"Window",               L"255 255 255" },
    { L"WindowFrame",          L"0 0 0"       },
    { L"MenuText",             L"0 0 0"       },
    { L"WindowText",           L"0 0 0"       },
    { L"TitleText",            L"255 255 255" },
    { L"ActiveBorder",         L"212 208 200" },
    { L"InactiveBorder",       L"212 208 200" },
    { L"AppWorkSpace",         L"128 128 128" },
    { L"Hilight",              L"10 36 106"   },
    { L"HilightText",          L"255 255 255" },
    { L"ButtonFace",           L"212 208 200" },
    { L"ButtonShadow",         L"128 128 128" },
    { L"GrayText",             L"128 128 128" },
    { L"ButtonText",           L"0 0 0"       },
    { L"InactiveTitleText",    L"212 208 200" },
    { L"ButtonHilight",        L"255 255 255" },
    { L"ButtonDkShadow",       L"64 64 64"    },
    { L"ButtonLight",          L"212 208 200" },
    { L"InfoText",             L"0 0 0"       },
    { L"InfoWindow",           L"255 255 225" },
    { L"ButtonAlternateFace",  L"181 181 181" },
    { L"HotTrackingColor",     L"0 0 200"     },
    { L"GradientActiveTitle",  L"166 202 240" },
    { L"GradientInactiveTitle", L"192 192 192" },
    { L"MenuHilight",          L"10 36 106"   },
    { L"MenuBar",              L"212 208 200" },
};

static void write_winrt_colors(const struct winrt_color *colors, size_t count, const WCHAR *key_path)
{
    HKEY hkey;
    size_t i;

    if (RegCreateKeyW(HKEY_CURRENT_USER, key_path, &hkey)) return;
    for (i = 0; i < count; i++)
        RegSetValueExW(hkey, colors[i].name, 0, REG_SZ, (const BYTE *)colors[i].value,
                       (lstrlenW(colors[i].value) + 1) * sizeof(WCHAR));
    RegCloseKey(hkey);
}

static void apply_winrt_theme(BOOL dark)
{
    const struct winrt_color *colors = dark ? dark_winrt_colors : light_winrt_colors;
    size_t count = dark ? ARRAY_SIZE(dark_winrt_colors) : ARRAY_SIZE(light_winrt_colors);
    HKEY hkey;
    WCHAR active[2];

    /* Live palette and the unthemed backup uxtheme restores on theme
     * deactivation must agree, or Apply would bring back the other one. */
    write_winrt_colors(colors, count, L"Control Panel\\Colors");
    write_winrt_colors(colors, count,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager\\Control Panel\\Colors");

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", &hkey))
    {
        active[0] = dark ? '0' : '1';
        active[1] = '\0';
        RegSetValueExW(hkey, L"ThemeActive", 0, REG_SZ, (const BYTE *)active, sizeof(WCHAR) * 2);
        if (dark)
        {
            RegDeleteValueW(hkey, L"DllName");
            RegDeleteValueW(hkey, L"ColorName");
            RegDeleteValueW(hkey, L"SizeName");
            RegDeleteValueW(hkey, L"LoadedBefore");
        }
        else
        {
            RegSetValueExW(hkey, L"DllName", 0, REG_SZ,
                (const BYTE *)L"C:\\windows\\resources\\themes\\aero\\aero.msstyles",
                (lstrlenW(L"C:\\windows\\resources\\themes\\aero\\aero.msstyles") + 1) * sizeof(WCHAR));
            RegSetValueExW(hkey, L"ColorName", 0, REG_SZ, (const BYTE *)L"Blue",
                           (lstrlenW(L"Blue") + 1) * sizeof(WCHAR));
            RegSetValueExW(hkey, L"SizeName", 0, REG_SZ, (const BYTE *)L"NormalSize",
                           (lstrlenW(L"NormalSize") + 1) * sizeof(WCHAR));
            RegSetValueExW(hkey, L"LoadedBefore", 0, REG_SZ, (const BYTE *)L"1",
                           sizeof(WCHAR) * 2);
        }
        RegCloseKey(hkey);
    }

    /* Refresh in-memory system colors so already running windows repaint. */
    {
        COLORREF sys_colors[ARRAY_SIZE(dark_winrt_colors)];
        int indices[ARRAY_SIZE(dark_winrt_colors)];
        size_t i;
        for (i = 0; i < count; i++)
        {
            int r, g, b;
            if (swscanf(colors[i].value, L"%d %d %d", &r, &g, &b) == 3)
                sys_colors[i] = RGB(r, g, b);
            indices[i] = (int)i;
        }
        SetSysColors((int)count, indices, sys_colors);
    }
}

/*
 * Aero Dark: keep the Aero theme active, in its dark "Black" color
 * variant, instead of disabling it like the plain Dark WinRT choice.
 * The BLACK_INI in aero.msstyles already paints system colors dark;
 * re-assert the same palette (and the unthemed backup) so nothing
 * falls back to the white Blue palette, and mark the flags dark.
 */
static void apply_aero_dark_theme(void)
{
    HKEY hkey;
    DWORD dark_dword = 0;
    size_t i;

    write_winrt_colors(dark_winrt_colors, ARRAY_SIZE(dark_winrt_colors),
                       L"Control Panel\\Colors");
    write_winrt_colors(dark_winrt_colors, ARRAY_SIZE(dark_winrt_colors),
        L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager\\Control Panel\\Colors");

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", &hkey))
    {
        RegSetValueExW(hkey, L"ThemeActive", 0, REG_SZ, (const BYTE *)L"1",
                       sizeof(WCHAR) * 2);
        RegSetValueExW(hkey, L"DllName", 0, REG_SZ,
            (const BYTE *)L"C:\\windows\\resources\\themes\\aero\\aero.msstyles",
            (lstrlenW(L"C:\\windows\\resources\\themes\\aero\\aero.msstyles") + 1) * sizeof(WCHAR));
        RegSetValueExW(hkey, L"ColorName", 0, REG_SZ, (const BYTE *)L"Black",
                       (lstrlenW(L"Black") + 1) * sizeof(WCHAR));
        RegSetValueExW(hkey, L"SizeName", 0, REG_SZ, (const BYTE *)L"NormalSize",
                       (lstrlenW(L"NormalSize") + 1) * sizeof(WCHAR));
        RegSetValueExW(hkey, L"LoadedBefore", 0, REG_SZ, (const BYTE *)L"1",
                       sizeof(WCHAR) * 2);
        RegCloseKey(hkey);
    }

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", &hkey))
    {
        RegSetValueExW(hkey, L"AppsUseLightTheme", 0, REG_DWORD,
                       (const BYTE *)&dark_dword, sizeof(dark_dword));
        RegSetValueExW(hkey, L"SystemUsesLightTheme", 0, REG_DWORD,
                       (const BYTE *)&dark_dword, sizeof(dark_dword));
        RegCloseKey(hkey);
    }

    {
        COLORREF sys_colors[ARRAY_SIZE(dark_winrt_colors)];
        int indices[ARRAY_SIZE(dark_winrt_colors)];
        for (i = 0; i < ARRAY_SIZE(dark_winrt_colors); i++)
        {
            int r, g, b;
            if (swscanf(dark_winrt_colors[i].value, L"%d %d %d", &r, &g, &b) == 3)
                sys_colors[i] = RGB(r, g, b);
            indices[i] = (int)i;
        }
        SetSysColors((int)ARRAY_SIZE(dark_winrt_colors), indices, sys_colors);
    }
}

/* Palette-only theme: disable the .msstyles theme and write the fixed
 * palette to the live colors and to the unthemed backup uxtheme would
 * restore, so the choice survives the next program start. */
static void apply_palette_theme(const PaletteTheme *palette)
{
    HKEY hkey;
    DWORD light_dword = palette->dark ? 0 : 1;
    size_t i;

    for (i = 0; i < ARRAY_SIZE(dark_winrt_colors); i++)
    {
        WCHAR value[13];
        HKEY hk;
        lstrcpyW (value, palette->values[i]);
        if (!RegCreateKeyW(HKEY_CURRENT_USER, L"Control Panel\\Colors", &hk))
        {
            RegSetValueExW(hk, dark_winrt_colors[i].name, 0, REG_SZ,
                           (const BYTE *)value, (lstrlenW(value) + 1) * sizeof(WCHAR));
            RegCloseKey(hk);
        }
        if (!RegCreateKeyW(HKEY_CURRENT_USER,
                L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager\\Control Panel\\Colors", &hk))
        {
            RegSetValueExW(hk, dark_winrt_colors[i].name, 0, REG_SZ,
                           (const BYTE *)value, (lstrlenW(value) + 1) * sizeof(WCHAR));
            RegCloseKey(hk);
        }
    }

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", &hkey))
    {
        RegSetValueExW(hkey, L"ThemeActive", 0, REG_SZ, (const BYTE *)L"0",
                       sizeof(WCHAR) * 2);
        RegDeleteValueW(hkey, L"DllName");
        RegDeleteValueW(hkey, L"ColorName");
        RegDeleteValueW(hkey, L"SizeName");
        RegDeleteValueW(hkey, L"LoadedBefore");
        RegCloseKey(hkey);
    }

    if (!RegCreateKeyW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", &hkey))
    {
        RegSetValueExW(hkey, L"AppsUseLightTheme", 0, REG_DWORD,
                       (const BYTE *)&light_dword, sizeof(light_dword));
        RegSetValueExW(hkey, L"SystemUsesLightTheme", 0, REG_DWORD,
                       (const BYTE *)&light_dword, sizeof(light_dword));
        RegCloseKey(hkey);
    }

    {
        COLORREF sys_colors[ARRAY_SIZE(dark_winrt_colors)];
        int indices[ARRAY_SIZE(dark_winrt_colors)];
        for (i = 0; i < ARRAY_SIZE(dark_winrt_colors); i++)
        {
            int r, g, b;
            if (swscanf(palette->values[i], L"%d %d %d", &r, &g, &b) == 3)
                sys_colors[i] = RGB(r, g, b);
            indices[i] = (int)i;
        }
        SetSysColors((int)ARRAY_SIZE(dark_winrt_colors), indices, sys_colors);
    }
}

static BOOL CALLBACK post_theme_changed_child(HWND hwnd, LPARAM lparam)
{
    PostMessageW(hwnd, WM_THEMECHANGED, 0, 0);
    return TRUE;
}

static BOOL CALLBACK post_theme_changed(HWND hwnd, LPARAM lparam)
{
    PostMessageW(hwnd, WM_THEMECHANGED, 0, 0);
    EnumChildWindows(hwnd, post_theme_changed_child, 0);
    return TRUE;
}

/* The registry is final now: make running applications follow it */
static void notify_running_apps(void)
{
    /* same counter as in dlls/uxtheme/system.c, makes uxtheme reload the theme */
    LONG serial = HandleToLong(GetPropW(GetDesktopWindow(), L"ux_themeserial"));

    SetPropW(GetDesktopWindow(), L"ux_themeserial", LongToHandle(serial + 1));
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet",
                        SMTO_ABORTIFHUNG, 2000, NULL);
    EnumWindows(post_theme_changed, 0);
    RedrawWindow(NULL, NULL, 0, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

static void apply_theme(HWND dialog)
{
    int themeIndex, colorIndex, sizeIndex;

    if (!theme_dirty) return;

    themeIndex = SendMessageW (GetDlgItem (dialog, IDC_THEME_THEMECOMBO),
        CB_GETCURSEL, 0, 0);
    colorIndex = SendMessageW (GetDlgItem (dialog, IDC_THEME_COLORCOMBO),
        CB_GETCURSEL, 0, 0);
    sizeIndex = SendMessageW (GetDlgItem (dialog, IDC_THEME_SIZECOMBO),
        CB_GETCURSEL, 0, 0);

    if (themeIndex > 0)
    {
        ThemeFile* theme = DSA_GetItemPtr (themeFiles, themeIndex - 1);
        const PaletteTheme *palette;
        if (is_palette_theme_entry (theme) &&
            (palette = find_palette_theme (theme->fancyName)) != NULL)
        {
            /* No .msstyles file: apply the fixed palette directly and
             * do not let the WinRT combo override it. */
            apply_palette_theme (palette);
            notify_running_apps();
            theme_dirty = FALSE;
            return;
        }
    }

    do_apply_theme (dialog, themeIndex, colorIndex, sizeIndex);
    if (is_aero_dark_selection(themeIndex, colorIndex))
    {
        /* Aero Dark must stay active (ThemeActive=1, ColorName=Black);
         * the plain WinRT Dark path would disable the theme instead. */
        apply_aero_dark_theme();
    }
    else
    {
        /* do_apply_theme may restore the unthemed backup or an .msstyles
         * palette, undoing the WinRT choice made above. Re-assert the
         * palette matching the WinRT combo (0 = Light, 1 = Dark). */
        apply_winrt_theme(SendMessageW (GetDlgItem (dialog, IDC_THEME_APPCOMBO),
                                        CB_GETCURSEL, 0, 0) == 1);
    }
    notify_running_apps();
    theme_dirty = FALSE;
}

static struct
{
    int sm_idx, color_idx;
    const WCHAR *color_reg;
    int size;
    COLORREF color;
    LOGFONTW lf;
} metrics[] =
{
    {-1,                COLOR_BTNFACE,          L"ButtonFace"    }, /* IDC_SYSPARAMS_BUTTON */
    {-1,                COLOR_BTNTEXT,          L"ButtonText"    }, /* IDC_SYSPARAMS_BUTTON_TEXT */
    {-1,                COLOR_BACKGROUND,       L"Background"    }, /* IDC_SYSPARAMS_DESKTOP */
    {SM_CXMENUSIZE,     COLOR_MENU,             L"Menu"          }, /* IDC_SYSPARAMS_MENU */
    {-1,                COLOR_MENUTEXT,         L"MenuText"      }, /* IDC_SYSPARAMS_MENU_TEXT */
    {SM_CXVSCROLL,      COLOR_SCROLLBAR,        L"Scrollbar"     }, /* IDC_SYSPARAMS_SCROLLBAR */
    {-1,                COLOR_HIGHLIGHT,        L"Hilight"       }, /* IDC_SYSPARAMS_SELECTION */
    {-1,                COLOR_HIGHLIGHTTEXT,    L"HilightText"   }, /* IDC_SYSPARAMS_SELECTION_TEXT */
    {-1,                COLOR_INFOBK,           L"InfoWindow"    }, /* IDC_SYSPARAMS_TOOLTIP */
    {-1,                COLOR_INFOTEXT,         L"InfoText"      }, /* IDC_SYSPARAMS_TOOLTIP_TEXT */
    {-1,                COLOR_WINDOW,           L"Window"        }, /* IDC_SYSPARAMS_WINDOW */
    {-1,                COLOR_WINDOWTEXT,       L"WindowText"    }, /* IDC_SYSPARAMS_WINDOW_TEXT */
    {SM_CYSIZE,         COLOR_ACTIVECAPTION,    L"ActiveTitle"   }, /* IDC_SYSPARAMS_ACTIVE_TITLE */
    {-1,                COLOR_CAPTIONTEXT,      L"TitleText"     }, /* IDC_SYSPARAMS_ACTIVE_TITLE_TEXT */
    {-1,                COLOR_INACTIVECAPTION,  L"InactiveTitle" }, /* IDC_SYSPARAMS_INACTIVE_TITLE */
    {-1,                COLOR_INACTIVECAPTIONTEXT,L"InactiveTitleText" }, /* IDC_SYSPARAMS_INACTIVE_TITLE_TEXT */
    {-1,                -1,                     L"MsgBoxText"    }, /* IDC_SYSPARAMS_MSGBOX_TEXT */
    {-1,                COLOR_APPWORKSPACE,     L"AppWorkSpace"  }, /* IDC_SYSPARAMS_APPWORKSPACE */
    {-1,                COLOR_WINDOWFRAME,      L"WindowFrame"   }, /* IDC_SYSPARAMS_WINDOW_FRAME */
    {-1,                COLOR_ACTIVEBORDER,     L"ActiveBorder"  }, /* IDC_SYSPARAMS_ACTIVE_BORDER */
    {-1,                COLOR_INACTIVEBORDER,   L"InactiveBorder" }, /* IDC_SYSPARAMS_INACTIVE_BORDER */
    {-1,                COLOR_BTNSHADOW,        L"ButtonShadow"  }, /* IDC_SYSPARAMS_BUTTON_SHADOW */
    {-1,                COLOR_GRAYTEXT,         L"GrayText"      }, /* IDC_SYSPARAMS_GRAY_TEXT */
    {-1,                COLOR_BTNHIGHLIGHT,     L"ButtonHilight" }, /* IDC_SYSPARAMS_BUTTON_HIGHLIGHT */
    {-1,                COLOR_3DDKSHADOW,       L"ButtonDkShadow" }, /* IDC_SYSPARAMS_BUTTON_DARK_SHADOW */
    {-1,                COLOR_3DLIGHT,          L"ButtonLight"   }, /* IDC_SYSPARAMS_BUTTON_LIGHT */
    {-1,                COLOR_ALTERNATEBTNFACE, L"ButtonAlternateFace" }, /* IDC_SYSPARAMS_BUTTON_ALTERNATE */
    {-1,                COLOR_HOTLIGHT,         L"HotTrackingColor" }, /* IDC_SYSPARAMS_HOT_TRACKING */
    {-1,                COLOR_GRADIENTACTIVECAPTION, L"GradientActiveTitle" }, /* IDC_SYSPARAMS_ACTIVE_TITLE_GRADIENT */
    {-1,                COLOR_GRADIENTINACTIVECAPTION, L"GradientInactiveTitle" }, /* IDC_SYSPARAMS_INACTIVE_TITLE_GRADIENT */
    {-1,                COLOR_MENUHILIGHT,      L"MenuHilight"   }, /* IDC_SYSPARAMS_MENU_HIGHLIGHT */
    {-1,                COLOR_MENUBAR,          L"MenuBar"       }, /* IDC_SYSPARAMS_MENUBAR */
};

static void save_sys_color(int idx, COLORREF clr)
{
    WCHAR buffer[13];

    swprintf(buffer, ARRAY_SIZE(buffer), L"%d %d %d",  GetRValue (clr), GetGValue (clr), GetBValue (clr));
    set_reg_key(HKEY_CURRENT_USER, L"Control Panel\\Colors", metrics[idx].color_reg, buffer);
}

static void set_color_from_theme(const WCHAR *keyName, COLORREF color)
{
    int i;

    for (i=0; i < ARRAY_SIZE(metrics); i++)
    {
        if (wcsicmp(metrics[i].color_reg, keyName)==0)
        {
            metrics[i].color = color;
            save_sys_color(i, color);
            break;
        }
    }
}

static void do_parse_theme(WCHAR *file)
{
    WCHAR *keyName, keyNameValue[MAX_PATH];
    DWORD len, allocLen = 512;
    WCHAR *keyNamePtr = NULL;
    int red = 0, green = 0, blue = 0;
    COLORREF color;

    WINE_TRACE("%s\n", wine_dbgstr_w(file));
    keyName = malloc(sizeof(*keyName) * allocLen);
    for (;;)
    {
        assert(keyName);
        len = GetPrivateProfileStringW(L"Control Panel\\Colors", NULL, NULL, keyName,
                                       allocLen, file);
        if (len < allocLen - 2)
            break;

        allocLen *= 2;
        keyName = realloc(keyName, sizeof(*keyName) * allocLen);
    }

    keyNamePtr = keyName;
    while (*keyNamePtr!=0) {
        GetPrivateProfileStringW(L"Control Panel\\Colors", keyNamePtr, NULL, keyNameValue,
                                 MAX_PATH, file);

        WINE_TRACE("parsing key: %s with value: %s\n",
                   wine_dbgstr_w(keyNamePtr), wine_dbgstr_w(keyNameValue));

        swscanf(keyNameValue, L"%d %d %d", &red, &green, &blue);

        color = RGB((BYTE)red, (BYTE)green, (BYTE)blue);
        set_color_from_theme(keyNamePtr, color);

        keyNamePtr+=lstrlenW(keyNamePtr);
        keyNamePtr++;
    }
    free(keyName);
}

static void on_theme_install(HWND dialog)
{
  static const WCHAR filterMask[] = L"\0*.msstyles;*.theme\0";
  OPENFILENAMEW ofn;
  WCHAR filetitle[MAX_PATH];
  WCHAR file[MAX_PATH];
  WCHAR filter[100];
  WCHAR title[100];

  LoadStringW(GetModuleHandleW(NULL), IDS_THEMEFILE, filter, ARRAY_SIZE(filter) - ARRAY_SIZE(filterMask));
  memcpy(filter + lstrlenW (filter), filterMask, sizeof(filterMask));
  LoadStringW(GetModuleHandleW(NULL), IDS_THEMEFILE_SELECT, title, ARRAY_SIZE(title));

  ofn.lStructSize = sizeof(OPENFILENAMEW);
  ofn.hwndOwner = dialog;
  ofn.hInstance = 0;
  ofn.lpstrFilter = filter;
  ofn.lpstrCustomFilter = NULL;
  ofn.nMaxCustFilter = 0;
  ofn.nFilterIndex = 0;
  ofn.lpstrFile = file;
  ofn.lpstrFile[0] = '\0';
  ofn.nMaxFile = ARRAY_SIZE(file);
  ofn.lpstrFileTitle = filetitle;
  ofn.lpstrFileTitle[0] = '\0';
  ofn.nMaxFileTitle = ARRAY_SIZE(filetitle);
  ofn.lpstrInitialDir = NULL;
  ofn.lpstrTitle = title;
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_ENABLESIZING;
  ofn.nFileOffset = 0;
  ofn.nFileExtension = 0;
  ofn.lpstrDefExt = NULL;
  ofn.lCustData = 0;
  ofn.lpfnHook = NULL;
  ofn.lpTemplateName = NULL;

  if (GetOpenFileNameW(&ofn))
  {
      WCHAR themeFilePath[MAX_PATH];
      SHFILEOPSTRUCTW shfop;

      if (FAILED (SHGetFolderPathW (NULL, CSIDL_RESOURCES|CSIDL_FLAG_CREATE, NULL, 
          SHGFP_TYPE_CURRENT, themeFilePath))) return;

      if (lstrcmpiW(PathFindExtensionW(filetitle), L".theme")==0)
      {
          do_parse_theme(file);
          SendMessageW(GetParent(dialog), PSM_CHANGED, 0, 0);
          return;
      }

      PathRemoveExtensionW (filetitle);

      /* Construct path into which the theme file goes */
      lstrcatW (themeFilePath, L"\\themes\\");
      lstrcatW (themeFilePath, filetitle);

      /* Create the directory */
      SHCreateDirectoryExW (dialog, themeFilePath, NULL);

      /* Append theme file name itself */
      lstrcatW (themeFilePath, L"\\");
      lstrcatW (themeFilePath, PathFindFileNameW (file));
      /* SHFileOperation() takes lists as input, so double-nullterminate */
      themeFilePath[lstrlenW (themeFilePath)+1] = 0;
      file[lstrlenW (file)+1] = 0;

      /* Do the copying */
      WINE_TRACE("copying: %s -> %s\n", wine_dbgstr_w (file), 
          wine_dbgstr_w (themeFilePath));
      shfop.hwnd = dialog;
      shfop.wFunc = FO_COPY;
      shfop.pFrom = file;
      shfop.pTo = themeFilePath;
      shfop.fFlags = FOF_NOCONFIRMMKDIR;
      if (SHFileOperationW (&shfop) == 0)
      {
          scan_theme_files();
          if (!fill_theme_list (GetDlgItem (dialog, IDC_THEME_THEMECOMBO),
              GetDlgItem (dialog, IDC_THEME_COLORCOMBO),
              GetDlgItem (dialog, IDC_THEME_SIZECOMBO)))
          {
              SendMessageW (GetDlgItem (dialog, IDC_THEME_COLORCOMBO), CB_SETCURSEL, -1, 0);
              SendMessageW (GetDlgItem (dialog, IDC_THEME_SIZECOMBO), CB_SETCURSEL, -1, 0);
              enable_size_and_color_controls (dialog, FALSE);
          }
          else
          {
              enable_size_and_color_controls (dialog, TRUE);
          }
      }
      else
          WINE_TRACE("copy operation failed\n");
  }
  else WINE_TRACE("user cancelled\n");
}

/* Information about symbolic link targets of certain User Shell Folders. */
struct ShellFolderInfo {
    int nFolder;
    char szLinkTarget[FILENAME_MAX]; /* in unix locale */
};

#define CSIDL_DOWNLOADS 0x0047

static struct ShellFolderInfo asfiInfo[] = {
    { CSIDL_DESKTOP,  "" },
    { CSIDL_PERSONAL, "" },
    { CSIDL_MYPICTURES, "" },
    { CSIDL_MYMUSIC, "" },
    { CSIDL_MYVIDEO, "" },
    { CSIDL_DOWNLOADS, "" },
    { CSIDL_TEMPLATES, "" }
};

static struct ShellFolderInfo *psfiSelected = NULL;

static void init_shell_folder_listview_headers(HWND dialog) {
    LVCOLUMNW listColumn;
    RECT viewRect;
    WCHAR szShellFolder[64] = L"Shell Folder";
    WCHAR szLinksTo[64] = L"Links to";
    int width;

    LoadStringW(GetModuleHandleW(NULL), IDS_SHELL_FOLDER, szShellFolder, ARRAY_SIZE(szShellFolder));
    LoadStringW(GetModuleHandleW(NULL), IDS_LINKS_TO, szLinksTo, ARRAY_SIZE(szLinksTo));

    GetClientRect(GetDlgItem(dialog, IDC_LIST_SFPATHS), &viewRect);
    width = (viewRect.right - viewRect.left) / 3;

    listColumn.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    listColumn.pszText = szShellFolder;
    listColumn.cchTextMax = lstrlenW(listColumn.pszText);
    listColumn.cx = width;

    SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_INSERTCOLUMNW, 0, (LPARAM) &listColumn);

    listColumn.pszText = szLinksTo;
    listColumn.cchTextMax = lstrlenW(listColumn.pszText);
    listColumn.cx = viewRect.right - viewRect.left - width - 1;

    SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_INSERTCOLUMNW, 1, (LPARAM) &listColumn);
}

/* Reads the currently set shell folder symbol link targets into asfiInfo. */
static void read_shell_folder_link_targets(void) {
    WCHAR wszPath[MAX_PATH];
    int i;

    for (i=0; i<ARRAY_SIZE(asfiInfo); i++) {
        asfiInfo[i].szLinkTarget[0] = '\0';
        if (SUCCEEDED( SHGetFolderPathW( NULL, asfiInfo[i].nFolder | CSIDL_FLAG_DONT_VERIFY, NULL,
                                         SHGFP_TYPE_CURRENT, wszPath )))
            query_shell_folder( wszPath, asfiInfo[i].szLinkTarget, FILENAME_MAX );
    }
}

static void update_shell_folder_listview(HWND dialog) {
    int i;
    LVITEMW item;
    LONG lSelected = SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_GETNEXTITEM, -1,
                                        MAKELPARAM(LVNI_SELECTED,0));

    SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_DELETEALLITEMS, 0, 0);

    for (i=0; i<ARRAY_SIZE(asfiInfo); i++) {
        WCHAR buffer[MAX_PATH];
        HRESULT hr;
        LPITEMIDLIST pidlCurrent;

        /* Some acrobatic to get the localized name of the shell folder */
        hr = SHGetFolderLocation(dialog, asfiInfo[i].nFolder, NULL, 0, &pidlCurrent);
        if (SUCCEEDED(hr)) { 
            LPSHELLFOLDER psfParent;
            LPCITEMIDLIST pidlLast;
            hr = SHBindToParent(pidlCurrent, &IID_IShellFolder, (LPVOID*)&psfParent, &pidlLast);
            if (SUCCEEDED(hr)) {
                STRRET strRet;
                hr = IShellFolder_GetDisplayNameOf(psfParent, pidlLast, SHGDN_FORADDRESSBAR, &strRet);
                if (SUCCEEDED(hr)) {
                    hr = StrRetToBufW(&strRet, pidlLast, buffer, MAX_PATH);
                }
                IShellFolder_Release(psfParent);
            }
            ILFree(pidlCurrent);
        }

        /* If there's a dangling symlink for the current shell folder, SHGetFolderLocation
         * will fail above. We fall back to the (non-verified) path of the shell folder. */
        if (FAILED(hr)) {
            hr = SHGetFolderPathW(dialog, asfiInfo[i].nFolder|CSIDL_FLAG_DONT_VERIFY, NULL,
                                 SHGFP_TYPE_CURRENT, buffer);
        }
    
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = i;
        item.iSubItem = 0;
        item.pszText = buffer;
        item.lParam = (LPARAM)&asfiInfo[i];
        SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_INSERTITEMW, 0, (LPARAM)&item);

        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.iSubItem = 1;
        item.pszText = strdupU2W(asfiInfo[i].szLinkTarget);
        SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_SETITEMW, 0, (LPARAM)&item);
        free(item.pszText);
    }

    /* Ensure that the previously selected item is selected again. */
    if (lSelected >= 0) {
        item.mask = LVIF_STATE;
        item.state = LVIS_SELECTED;
        item.stateMask = LVIS_SELECTED;
        SendDlgItemMessageW(dialog, IDC_LIST_SFPATHS, LVM_SETITEMSTATE, lSelected, (LPARAM)&item);
    }
}

static void on_shell_folder_selection_changed(HWND hDlg, LPNMLISTVIEW lpnm) {
    if (lpnm->uNewState & LVIS_SELECTED) {
        psfiSelected = (struct ShellFolderInfo *)lpnm->lParam;
        EnableWindow(GetDlgItem(hDlg, IDC_LINK_SFPATH), 1);
        if (*psfiSelected->szLinkTarget) {
            WCHAR *link;
            CheckDlgButton(hDlg, IDC_LINK_SFPATH, BST_CHECKED);
            EnableWindow(GetDlgItem(hDlg, IDC_EDIT_SFPATH), 1);
            EnableWindow(GetDlgItem(hDlg, IDC_BROWSE_SFPATH), 1);
            link = strdupU2W(psfiSelected->szLinkTarget);
            set_textW(hDlg, IDC_EDIT_SFPATH, link);
            free(link);
        } else {
            CheckDlgButton(hDlg, IDC_LINK_SFPATH, BST_UNCHECKED);
            EnableWindow(GetDlgItem(hDlg, IDC_EDIT_SFPATH), 0);
            EnableWindow(GetDlgItem(hDlg, IDC_BROWSE_SFPATH), 0);
            set_text(hDlg, IDC_EDIT_SFPATH, "");
        }
    } else {
        psfiSelected = NULL;
        CheckDlgButton(hDlg, IDC_LINK_SFPATH, BST_UNCHECKED);
        set_text(hDlg, IDC_EDIT_SFPATH, "");
        EnableWindow(GetDlgItem(hDlg, IDC_LINK_SFPATH), 0);
        EnableWindow(GetDlgItem(hDlg, IDC_EDIT_SFPATH), 0);
        EnableWindow(GetDlgItem(hDlg, IDC_BROWSE_SFPATH), 0);
    }
}

/* Keep the contents of the edit control, the listview control and the symlink 
 * information in sync. */
static void on_shell_folder_edit_changed(HWND hDlg) {
    LVITEMW item;
    WCHAR *text = get_text(hDlg, IDC_EDIT_SFPATH);
    LONG iSel = SendDlgItemMessageW(hDlg, IDC_LIST_SFPATHS, LVM_GETNEXTITEM, -1,
                                    MAKELPARAM(LVNI_SELECTED,0));

    if (!text || !psfiSelected || iSel < 0) {
        free(text);
        return;
    }

    WideCharToMultiByte(CP_UNIXCP, 0, text, -1,
                        psfiSelected->szLinkTarget, FILENAME_MAX, NULL, NULL);

    item.mask = LVIF_TEXT;
    item.iItem = iSel;
    item.iSubItem = 1;
    item.pszText = text;
    SendDlgItemMessageW(hDlg, IDC_LIST_SFPATHS, LVM_SETITEMW, 0, (LPARAM)&item);

    free(text);

    SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
}

static void apply_shell_folder_changes(void) {
    WCHAR wszPath[MAX_PATH];
    int i;

    for (i=0; i<ARRAY_SIZE(asfiInfo); i++) {
        if (SUCCEEDED( SHGetFolderPathW( NULL, asfiInfo[i].nFolder | CSIDL_FLAG_CREATE, NULL,
                                         SHGFP_TYPE_CURRENT, wszPath )))
            set_shell_folder( wszPath, asfiInfo[i].szLinkTarget );
    }
}

static void refresh_sysparams(HWND hDlg)
{
    int i;

    for (i = 0; i < ARRAY_SIZE(metrics); i++)
    {
        if (metrics[i].sm_idx != -1)
            metrics[i].size = GetSystemMetrics(metrics[i].sm_idx);
        if (metrics[i].color_idx != -1)
            metrics[i].color = GetSysColor(metrics[i].color_idx);
    }

    on_sysparam_change(hDlg);
}

static void read_sysparams(HWND hDlg)
{
    WCHAR buffer[256];
    HWND list = GetDlgItem(hDlg, IDC_SYSPARAM_COMBO);
    NONCLIENTMETRICSW nonclient_metrics;
    int i, idx;

    for (i = 0; i < ARRAY_SIZE(metrics); i++)
    {
        LoadStringW(GetModuleHandleW(NULL), i + IDC_SYSPARAMS_BUTTON, buffer, ARRAY_SIZE(buffer));
        idx = SendMessageW(list, CB_ADDSTRING, 0, (LPARAM)buffer);
        if (idx != CB_ERR) SendMessageW(list, CB_SETITEMDATA, idx, i);

        if (metrics[i].sm_idx != -1)
            metrics[i].size = GetSystemMetrics(metrics[i].sm_idx);
        if (metrics[i].color_idx != -1)
            metrics[i].color = GetSysColor(metrics[i].color_idx);
    }

    nonclient_metrics.cbSize = sizeof(NONCLIENTMETRICSW);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICSW), &nonclient_metrics, 0);

    memcpy(&(metrics[IDC_SYSPARAMS_MENU_TEXT - IDC_SYSPARAMS_BUTTON].lf),
           &(nonclient_metrics.lfMenuFont), sizeof(LOGFONTW));
    memcpy(&(metrics[IDC_SYSPARAMS_ACTIVE_TITLE_TEXT - IDC_SYSPARAMS_BUTTON].lf),
           &(nonclient_metrics.lfCaptionFont), sizeof(LOGFONTW));
    memcpy(&(metrics[IDC_SYSPARAMS_TOOLTIP_TEXT - IDC_SYSPARAMS_BUTTON].lf),
           &(nonclient_metrics.lfStatusFont), sizeof(LOGFONTW));
    memcpy(&(metrics[IDC_SYSPARAMS_MSGBOX_TEXT - IDC_SYSPARAMS_BUTTON].lf),
           &(nonclient_metrics.lfMessageFont), sizeof(LOGFONTW));
}

static void apply_sysparams(void)
{
    NONCLIENTMETRICSW ncm;
    int i, cnt = 0;
    int colors_idx[ARRAY_SIZE(metrics)];
    COLORREF colors[ARRAY_SIZE(metrics)];
    HDC hdc;
    int dpi;

    hdc = GetDC( 0 );
    dpi = GetDeviceCaps( hdc, LOGPIXELSY );
    ReleaseDC( 0, hdc );

    ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);

    /* convert metrics back to twips */
    ncm.iMenuWidth = ncm.iMenuHeight =
        MulDiv( metrics[IDC_SYSPARAMS_MENU - IDC_SYSPARAMS_BUTTON].size, -1440, dpi );
    ncm.iCaptionWidth = ncm.iCaptionHeight =
        MulDiv( metrics[IDC_SYSPARAMS_ACTIVE_TITLE - IDC_SYSPARAMS_BUTTON].size, -1440, dpi );
    ncm.iScrollWidth = ncm.iScrollHeight =
        MulDiv( metrics[IDC_SYSPARAMS_SCROLLBAR - IDC_SYSPARAMS_BUTTON].size, -1440, dpi );
    ncm.iSmCaptionWidth = MulDiv( ncm.iSmCaptionWidth, -1440, dpi );
    ncm.iSmCaptionHeight = MulDiv( ncm.iSmCaptionHeight, -1440, dpi );

    ncm.lfMenuFont    = metrics[IDC_SYSPARAMS_MENU_TEXT - IDC_SYSPARAMS_BUTTON].lf;
    ncm.lfCaptionFont = metrics[IDC_SYSPARAMS_ACTIVE_TITLE_TEXT - IDC_SYSPARAMS_BUTTON].lf;
    ncm.lfStatusFont  = metrics[IDC_SYSPARAMS_TOOLTIP_TEXT - IDC_SYSPARAMS_BUTTON].lf;
    ncm.lfMessageFont = metrics[IDC_SYSPARAMS_MSGBOX_TEXT - IDC_SYSPARAMS_BUTTON].lf;

    SystemParametersInfoW(SPI_SETNONCLIENTMETRICS, sizeof(ncm), &ncm,
                          SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);

    for (i = 0; i < ARRAY_SIZE(metrics); i++)
        if (metrics[i].color_idx != -1)
        {
            colors_idx[cnt] = metrics[i].color_idx;
            colors[cnt++] = metrics[i].color;
        }
    SetSysColors(cnt, colors_idx, colors);
}

static void on_sysparam_change(HWND hDlg)
{
    int index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETCURSEL, 0, 0);

    index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETITEMDATA, index, 0);

    updating_ui = TRUE;

    EnableWindow(GetDlgItem(hDlg, IDC_SYSPARAM_COLOR_TEXT), metrics[index].color_idx != -1);
    EnableWindow(GetDlgItem(hDlg, IDC_SYSPARAM_COLOR), metrics[index].color_idx != -1);
    InvalidateRect(GetDlgItem(hDlg, IDC_SYSPARAM_COLOR), NULL, TRUE);

    EnableWindow(GetDlgItem(hDlg, IDC_SYSPARAM_SIZE_TEXT), metrics[index].sm_idx != -1);
    EnableWindow(GetDlgItem(hDlg, IDC_SYSPARAM_SIZE), metrics[index].sm_idx != -1);
    EnableWindow(GetDlgItem(hDlg, IDC_SYSPARAM_SIZE_UD), metrics[index].sm_idx != -1);
    if (metrics[index].sm_idx != -1)
        SendDlgItemMessageW(hDlg, IDC_SYSPARAM_SIZE_UD, UDM_SETPOS, 0, MAKELONG(metrics[index].size, 0));
    else
        set_text(hDlg, IDC_SYSPARAM_SIZE, "");

    EnableWindow(GetDlgItem(hDlg, IDC_SYSPARAM_FONT),
        index == IDC_SYSPARAMS_MENU_TEXT-IDC_SYSPARAMS_BUTTON ||
        index == IDC_SYSPARAMS_ACTIVE_TITLE_TEXT-IDC_SYSPARAMS_BUTTON ||
        index == IDC_SYSPARAMS_TOOLTIP_TEXT-IDC_SYSPARAMS_BUTTON ||
        index == IDC_SYSPARAMS_MSGBOX_TEXT-IDC_SYSPARAMS_BUTTON
    );

    updating_ui = FALSE;
}

static void on_draw_item(HWND hDlg, WPARAM wParam, LPARAM lParam)
{
    static HBRUSH black_brush = 0;
    LPDRAWITEMSTRUCT draw_info = (LPDRAWITEMSTRUCT)lParam;

    if (!black_brush) black_brush = CreateSolidBrush(0);

    if (draw_info->CtlID == IDC_SYSPARAM_COLOR)
    {
        UINT state;
        HTHEME theme;
        RECT buttonrect;

        theme = OpenThemeDataForDpi(NULL, WC_BUTTONW, GetDpiForWindow(hDlg));

        if (theme) {
            MARGINS margins;

            if (draw_info->itemState & ODS_DISABLED)
                state = PBS_DISABLED;
            else if (draw_info->itemState & ODS_SELECTED)
                state = PBS_PRESSED;
            else
                state = PBS_NORMAL;

            if (IsThemeBackgroundPartiallyTransparent(theme, BP_PUSHBUTTON, state))
                DrawThemeParentBackground(draw_info->hwndItem, draw_info->hDC, NULL);

            DrawThemeBackground(theme, draw_info->hDC, BP_PUSHBUTTON, state, &draw_info->rcItem, NULL);

            buttonrect = draw_info->rcItem;

            GetThemeMargins(theme, draw_info->hDC, BP_PUSHBUTTON, state, TMT_CONTENTMARGINS, &draw_info->rcItem, &margins);

            buttonrect.left += margins.cxLeftWidth;
            buttonrect.top += margins.cyTopHeight;
            buttonrect.right -= margins.cxRightWidth;
            buttonrect.bottom -= margins.cyBottomHeight;

            if (draw_info->itemState & ODS_FOCUS)
                DrawFocusRect(draw_info->hDC, &buttonrect);

            CloseThemeData(theme);
        } else {
            state = DFCS_ADJUSTRECT | DFCS_BUTTONPUSH;

            if (draw_info->itemState & ODS_DISABLED)
                state |= DFCS_INACTIVE;
            else
                state |= draw_info->itemState & ODS_SELECTED ? DFCS_PUSHED : 0;

            DrawFrameControl(draw_info->hDC, &draw_info->rcItem, DFC_BUTTON, state);

            buttonrect = draw_info->rcItem;
        }

        if (!(draw_info->itemState & ODS_DISABLED))
        {
            HBRUSH brush;
            int index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETCURSEL, 0, 0);

            index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETITEMDATA, index, 0);
            brush = CreateSolidBrush(metrics[index].color);

            InflateRect(&buttonrect, -1, -1);
            FrameRect(draw_info->hDC, &buttonrect, black_brush);
            InflateRect(&buttonrect, -1, -1);
            FillRect(draw_info->hDC, &buttonrect, brush);
            DeleteObject(brush);
        }
    }
}

static void on_select_font(HWND hDlg)
{
    CHOOSEFONTW cf;
    int index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETCURSEL, 0, 0);
    index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETITEMDATA, index, 0);

    ZeroMemory(&cf, sizeof(cf));
    cf.lStructSize = sizeof(CHOOSEFONTW);
    cf.hwndOwner = hDlg;
    cf.lpLogFont = &(metrics[index].lf);
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOSCRIPTSEL | CF_NOVERTFONTS;

    if (ChooseFontW(&cf))
        SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
}

static void init_mime_types(HWND hDlg)
{
    WCHAR *buf = get_reg_key(config_key, keypath(L"FileOpenAssociations"), L"Enable", L"Y");
    int state = IS_OPTION_TRUE(*buf) ? BST_CHECKED : BST_UNCHECKED;

    CheckDlgButton(hDlg, IDC_ENABLE_FILE_ASSOCIATIONS, state);

    free(buf);
}

static void update_mime_types(HWND hDlg)
{
    const WCHAR *state = L"Y";

    if (IsDlgButtonChecked(hDlg, IDC_ENABLE_FILE_ASSOCIATIONS) != BST_CHECKED)
        state = L"N";

    set_reg_key(config_key, keypath(L"FileOpenAssociations"), L"Enable", state);
}

static BOOL CALLBACK update_window_pos_proc(HWND hwnd, LPARAM lp)
{
    RECT rect;

    GetClientRect(hwnd, &rect);
    AdjustWindowRectEx(&rect, GetWindowLongW(hwnd, GWL_STYLE), !!GetMenu(hwnd),
                       GetWindowLongW(hwnd, GWL_EXSTYLE));
    SetWindowPos(hwnd, 0, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
    return TRUE;
}

/* Adjust the rectangle for top-level windows because the new non-client metrics may be different */
static void update_window_pos(void)
{
    EnumWindows(update_window_pos_proc, 0);
}

INT_PTR CALLBACK
ThemeDlgProc (HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg) {
        case WM_INITDIALOG:
            read_shell_folder_link_targets();
            init_shell_folder_listview_headers(hDlg);
            update_shell_folder_listview(hDlg);
            read_sysparams(hDlg);
            init_mime_types(hDlg);
            init_dialog(hDlg);
            break;

        case WM_DESTROY:
            free_theme_files();
            break;

        case WM_SHOWWINDOW:
            set_window_title(hDlg);
            break;

        case WM_COMMAND:
            switch(HIWORD(wParam)) {
                case CBN_SELCHANGE: {
                    if (updating_ui) break;
                    switch (LOWORD(wParam))
                    {
                        case IDC_THEME_APPCOMBO: /* fall through */
                        case IDC_THEME_THEMECOMBO:
                            on_theme_changed(hDlg, LOWORD(wParam) == IDC_THEME_THEMECOMBO);
                            break;
                        case IDC_THEME_COLORCOMBO: /* fall through */
                        case IDC_THEME_SIZECOMBO: theme_dirty = TRUE; break;
                        case IDC_SYSPARAM_COMBO: on_sysparam_change(hDlg); return FALSE;
                    }
                    SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                    break;
                }
                case EN_CHANGE: {
                    if (updating_ui) break;
                    switch (LOWORD(wParam))
                    {
                        case IDC_EDIT_SFPATH: on_shell_folder_edit_changed(hDlg); break;
                        case IDC_SYSPARAM_SIZE:
                        {
                            WCHAR *text = get_text(hDlg, IDC_SYSPARAM_SIZE);
                            int index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETCURSEL, 0, 0);

                            index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETITEMDATA, index, 0);

                            if (text)
                            {
                                metrics[index].size = wcstol(text, NULL, 10);
                                free(text);
                            }
                            else
                            {
                                /* for empty string set to minimum value */
                                SendDlgItemMessageW(hDlg, IDC_SYSPARAM_SIZE_UD, UDM_GETRANGE32, (WPARAM)&metrics[index].size, 0);
                            }

                            SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                            break;
                        }
                    }
                    break;
                }
                case BN_CLICKED:
                    switch (LOWORD(wParam))
                    {
                        case IDC_THEME_INSTALL:
                            on_theme_install (hDlg);
                            break;

                        case IDC_SYSPARAM_FONT:
                            on_select_font(hDlg);
                            break;

                        case IDC_BROWSE_SFPATH:
                        {
                            WCHAR link[FILENAME_MAX];
                            if (browse_for_unix_folder(hDlg, link)) {
                                WideCharToMultiByte(CP_UNIXCP, 0, link, -1,
                                                    psfiSelected->szLinkTarget, FILENAME_MAX,
                                                    NULL, NULL);
                                update_shell_folder_listview(hDlg);
                                SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                            }
                            break;
                        }

                        case IDC_LINK_SFPATH:
                            if (IsDlgButtonChecked(hDlg, IDC_LINK_SFPATH)) {
                                WCHAR link[FILENAME_MAX];
                                if (browse_for_unix_folder(hDlg, link)) {
                                    WideCharToMultiByte(CP_UNIXCP, 0, link, -1,
                                                        psfiSelected->szLinkTarget, FILENAME_MAX,
                                                        NULL, NULL);
                                    update_shell_folder_listview(hDlg);
                                    SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                                } else {
                                    CheckDlgButton(hDlg, IDC_LINK_SFPATH, BST_UNCHECKED);
                                }
                            } else {
                                psfiSelected->szLinkTarget[0] = '\0';
                                update_shell_folder_listview(hDlg);
                                SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                            }
                            break;    

                        case IDC_SYSPARAM_COLOR:
                        {
                            static COLORREF user_colors[16];
                            CHOOSECOLORW c_color;
                            int index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETCURSEL, 0, 0);

                            index = SendDlgItemMessageW(hDlg, IDC_SYSPARAM_COMBO, CB_GETITEMDATA, index, 0);

                            memset(&c_color, 0, sizeof(c_color));
                            c_color.lStructSize = sizeof(c_color);
                            c_color.lpCustColors = user_colors;
                            c_color.rgbResult = metrics[index].color;
                            c_color.Flags = CC_ANYCOLOR | CC_RGBINIT;
                            c_color.hwndOwner = hDlg;
                            if (ChooseColorW(&c_color))
                            {
                                metrics[index].color = c_color.rgbResult;
                                save_sys_color(index, metrics[index].color);
                                InvalidateRect(GetDlgItem(hDlg, IDC_SYSPARAM_COLOR), NULL, TRUE);
                                SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                            }
                            break;
                        }

                        case IDC_ENABLE_FILE_ASSOCIATIONS:
                            update_mime_types(hDlg);
                            SendMessageW(GetParent(hDlg), PSM_CHANGED, 0, 0);
                            break;
                    }
                    break;
            }
            break;
        
        case WM_NOTIFY:
            switch (((LPNMHDR)lParam)->code) {
                case PSN_KILLACTIVE: {
                    SetWindowLongPtrW(hDlg, DWLP_MSGRESULT, FALSE);
                    break;
                }
                case PSN_APPLY: {
                    apply();
                    apply_shell_folder_changes();
                    /* apply_sysparams() replays the sysparam colors
                     * snapshot taken before the theme change; it must run
                     * first, or it would undo the WinRT/palette applied
                     * by apply_theme() below (one-step lag). */
                    apply_sysparams();
                    apply_theme(hDlg);
                    read_shell_folder_link_targets();
                    update_shell_folder_listview(hDlg);
                    update_mime_types(hDlg);
                    update_window_pos();
                    SetWindowLongPtrW(hDlg, DWLP_MSGRESULT, PSNRET_NOERROR);
                    break;
                }
                case LVN_ITEMCHANGED: { 
                    if (wParam == IDC_LIST_SFPATHS)  
                        on_shell_folder_selection_changed(hDlg, (LPNMLISTVIEW)lParam);
                    break;
                }
                case PSN_SETACTIVE: {
                    update_dialog(hDlg);
                    break;
                }
            }
            break;

        case WM_DRAWITEM:
            on_draw_item(hDlg, wParam, lParam);
            break;

        default:
            break;
    }
    return FALSE;
}
