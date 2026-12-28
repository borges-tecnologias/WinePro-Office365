/*
 *
 * Copyright 2008 Alistair Leslie-Hughes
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
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winternl.h"
#include "wine/debug.h"

#include "slpublic.h"
#include "slerror.h"

WINE_DEFAULT_DEBUG_CHANNEL(slc);

/* Installed licenses are kept as files named after their license id. Nothing is ever
 * activated here: products with an installed license are always reported as unlicensed. */

static BOOL get_store_path(const WCHAR *name, WCHAR *path)
{
    static const WCHAR *dirs[] = { L"\\Wine", L"\\spp" };
    DWORD len = GetEnvironmentVariableW(L"ProgramData", path, MAX_PATH - 64);
    unsigned int i;

    if (!len || len >= MAX_PATH - 64) return FALSE;
    for (i = 0; i < ARRAY_SIZE(dirs); i++)
    {
        wcscat(path, dirs[i]);
        CreateDirectoryW(path, NULL);
    }
    wcscat(path, L"\\");
    wcscat(path, name);
    return TRUE;
}

static BOOL get_license_path(const SLID *id, WCHAR *path)
{
    WCHAR name[64];

    swprintf(name, ARRAY_SIZE(name), L"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x.xrm-ms",
             id->Data1, id->Data2, id->Data3, id->Data4[0], id->Data4[1], id->Data4[2], id->Data4[3],
             id->Data4[4], id->Data4[5], id->Data4[6], id->Data4[7]);
    return get_store_path(name, path);
}

/* the returned text is null-terminated */
static char *load_license(const WCHAR *path, UINT *size)
{
    DWORD len, read;
    HANDLE file;
    char *text;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    len = GetFileSize(file, NULL);
    if ((text = LocalAlloc(LMEM_FIXED, len + 1)))
    {
        if (ReadFile(file, text, len, &read, NULL) && read == len)
        {
            text[len] = 0;
            if (size) *size = len;
        }
        else
        {
            LocalFree(text);
            text = NULL;
        }
    }
    CloseHandle(file);
    return text;
}

static BOOL parse_guid(const char *text, const char *prefix, SLID *id)
{
    UNICODE_STRING str;
    WCHAR buffer[39];
    unsigned int i;

    if (!(text = strstr(text, prefix))) return FALSE;
    text += strlen(prefix);
    for (i = 0; i < 38; i++)
    {
        if (!text[i]) return FALSE;
        buffer[i] = (unsigned char)text[i];
    }
    buffer[38] = 0;
    RtlInitUnicodeString(&str, buffer);
    return !RtlGUIDFromString(&str, id);
}

static BOOL get_license_id(const char *text, SLID *id)
{
    return parse_guid(text, "licenseId=\"", id);
}

static BOOL get_license_sku(const char *text, SLID *id)
{
    return parse_guid(text, "name=\"productSkuId\">", id);
}

static BOOL get_license_app(const char *text, SLID *id)
{
    return parse_guid(text, "name=\"applicationId\">", id);
}

struct id_list
{
    UINT count, size;
    SLID *ids;
};

static BOOL add_id(struct id_list *list, const SLID *id)
{
    UINT i;

    for (i = 0; i < list->count; i++) if (IsEqualGUID(&list->ids[i], id)) return TRUE;
    if (list->count == list->size)
    {
        UINT size = max(16, list->size * 2);
        SLID *ids = LocalAlloc(LMEM_FIXED, size * sizeof(*ids));

        if (!ids) return FALSE;
        if (list->count) memcpy(ids, list->ids, list->count * sizeof(*ids));
        LocalFree(list->ids);
        list->ids = ids;
        list->size = size;
    }
    list->ids[list->count++] = *id;
    return TRUE;
}

/* Lists licenses or products, optionally only those of an application, a product or a license. */
static HRESULT query_licenses(const SLID *app, const SLID *sku, const SLID *license, SLIDTYPE type, struct id_list *list)
{
    WCHAR path[MAX_PATH], *name;
    WIN32_FIND_DATAW data;
    HRESULT hr = S_OK;
    HANDLE find;
    char *text;
    SLID id;

    memset(list, 0, sizeof(*list));
    if (!get_store_path(L"*.xrm-ms", path)) return E_FAIL;
    if ((find = FindFirstFileW(path, &data)) == INVALID_HANDLE_VALUE) return S_OK;
    name = wcsrchr(path, '\\') + 1;
    do
    {
        if (wcslen(data.cFileName) >= path + ARRAY_SIZE(path) - name) continue;
        wcscpy(name, data.cFileName);
        if (!(text = load_license(path, NULL))) continue;
        if ((!app || (get_license_app(text, &id) && IsEqualGUID(app, &id))) &&
            (!sku || (get_license_sku(text, &id) && IsEqualGUID(sku, &id))) &&
            (!license || (get_license_id(text, &id) && IsEqualGUID(license, &id))) &&
            (type == SL_ID_APPLICATION ? get_license_app(text, &id) :
             type == SL_ID_PRODUCT_SKU ? get_license_sku(text, &id) : get_license_id(text, &id)))
        {
            if (!add_id(list, &id)) hr = E_OUTOFMEMORY;
        }
        LocalFree(text);
    } while (hr == S_OK && FindNextFileW(find, &data));
    FindClose(find);

    if (FAILED(hr)) LocalFree(list->ids);
    return hr;
}

HRESULT WINAPI SLGetLicenseFileId(HSLC handle, UINT size, const BYTE *blob, SLID *id)
{
    BOOL ret;
    char *text;

    TRACE("(%p %u %p %p)\n", handle, size, blob, id);

    if (!size || !blob || !id) return E_INVALIDARG;
    if (!(text = LocalAlloc(LMEM_FIXED, size + 1))) return E_OUTOFMEMORY;
    memcpy(text, blob, size);
    text[size] = 0;
    ret = get_license_id(text, id);
    LocalFree(text);
    return ret ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI SLInstallLicense(HSLC handle, UINT size, const BYTE *blob, SLID *id)
{
    WCHAR path[MAX_PATH];
    DWORD written;
    HANDLE file;
    HRESULT hr;
    BOOL ret;

    TRACE("(%p %u %p %p)\n", handle, size, blob, id);

    if (FAILED(hr = SLGetLicenseFileId(handle, size, blob, id))) return hr;
    if (!get_license_path(id, path)) return E_FAIL;

    file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
    ret = WriteFile(file, blob, size, &written, NULL) && written == size;
    CloseHandle(file);
    if (ret) return S_OK;
    DeleteFileW(path);
    return E_FAIL;
}

HRESULT WINAPI SLUninstallLicense(HSLC handle, const SLID *id)
{
    WCHAR path[MAX_PATH];

    TRACE("(%p %s)\n", handle, wine_dbgstr_guid(id));

    if (!id) return E_INVALIDARG;
    if (!get_license_path(id, path)) return E_FAIL;
    return DeleteFileW(path) ? S_OK : SL_E_LICENSE_FILE_NOT_INSTALLED;
}

HRESULT WINAPI SLGetLicense(HSLC handle, const SLID *id, UINT *size, BYTE **blob)
{
    WCHAR path[MAX_PATH];

    TRACE("(%p %s %p %p)\n", handle, wine_dbgstr_guid(id), size, blob);

    if (!id || !size || !blob) return E_INVALIDARG;
    if (!get_license_path(id, path)) return E_FAIL;
    *blob = (BYTE *)load_license(path, size);
    return *blob ? S_OK : SL_E_LICENSE_FILE_NOT_INSTALLED;
}

HRESULT WINAPI SLGetSLIDList(HSLC handle, SLIDTYPE query_type, const SLID *query, SLIDTYPE type, UINT *count, SLID **ids)
{
    const SLID *app = NULL, *sku = NULL, *license = NULL;
    struct id_list list;
    HRESULT hr;

    TRACE("(%p %u %s %u %p %p)\n", handle, query_type, wine_dbgstr_guid(query), type, count, ids);

    if (!count || !ids) return E_INVALIDARG;
    *count = 0;
    *ids = NULL;

    switch (query_type)
    {
    case SL_ID_APPLICATION: app = query; break;
    case SL_ID_PRODUCT_SKU: sku = query; break;
    case SL_ID_LICENSE:
    case SL_ID_LICENSE_FILE: license = query; break;
    case SL_ID_ALL_LICENSES:
    case SL_ID_ALL_LICENSE_FILES: break;
    default:
        FIXME("unsupported query type %u\n", query_type);
        return SL_E_VALUE_NOT_FOUND;
    }
    if (type == SL_ID_PKEY) return S_OK; /* there are no product keys */
    if (type > SL_ID_LICENSE) return E_INVALIDARG;

    if (FAILED(hr = query_licenses(app, sku, license, type, &list))) return hr;
    *count = list.count;
    *ids = list.ids;
    return S_OK;
}

HRESULT WINAPI SLGetInstalledProductKeyIds(HSLC handle, const SLID *sku, UINT *count, SLID **ids)
{
    TRACE("(%p %s %p %p)\n", handle, wine_dbgstr_guid(sku), count, ids);

    if (!count || !ids) return E_INVALIDARG;
    *count = 0;
    *ids = NULL;
    return S_OK;
}

HRESULT WINAPI SLGetPKeyInformation(HSLC handle, const SLID *id, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    TRACE("(%p %s %s %p %p %p)\n", handle, wine_dbgstr_guid(id), debugstr_w(name), type, size, value);

    return SL_E_PKEY_NOT_INSTALLED;
}

static HRESULT get_information(const SLID *sku, const SLID *license, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    char prefix[128], *text = NULL, *start = NULL, *end = NULL;
    HRESULT hr = SL_E_VALUE_NOT_FOUND;
    struct id_list list;
    WCHAR path[MAX_PATH];
    UINT i, len;

    if (!name || !size || !value || wcslen(name) > 100) return E_INVALIDARG;
    if (FAILED(hr = query_licenses(NULL, sku, license, SL_ID_LICENSE, &list))) return hr;
    hr = list.count ? SL_E_VALUE_NOT_FOUND : sku ? SL_E_PRODUCT_SKU_NOT_INSTALLED : SL_E_LICENSE_FILE_NOT_INSTALLED;

    sprintf(prefix, "<tm:infoStr name=\"%ls\">", name);
    for (i = 0; i < list.count && hr != S_OK; i++)
    {
        if (!get_license_path(&list.ids[i], path) || !(text = load_license(path, NULL))) continue;
        if ((start = strstr(text, prefix)) && (end = strchr(start += strlen(prefix), '<')))
        {
            len = MultiByteToWideChar(CP_UTF8, 0, start, end - start, NULL, 0);
            if ((*value = LocalAlloc(LMEM_ZEROINIT, (len + 1) * sizeof(WCHAR))))
            {
                MultiByteToWideChar(CP_UTF8, 0, start, end - start, (WCHAR *)*value, len);
                *size = (len + 1) * sizeof(WCHAR);
                if (type) *type = SL_DATA_SZ;
                hr = S_OK;
            }
        }
        LocalFree(text);
    }
    LocalFree(list.ids);
    return hr;
}

HRESULT WINAPI SLGetProductSkuInformation(HSLC handle, const SLID *sku, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    TRACE("(%p %s %s %p %p %p)\n", handle, wine_dbgstr_guid(sku), debugstr_w(name), type, size, value);

    if (!sku) return E_INVALIDARG;
    return get_information(sku, NULL, name, type, size, value);
}

HRESULT WINAPI SLGetLicenseInformation(HSLC handle, const SLID *id, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    TRACE("(%p %s %s %p %p %p)\n", handle, wine_dbgstr_guid(id), debugstr_w(name), type, size, value);

    if (!id) return E_INVALIDARG;
    return get_information(NULL, id, name, type, size, value);
}

HRESULT WINAPI SLGetServiceInformation(HSLC handle, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p %s %p %p %p) stub\n", handle, debugstr_w(name), type, size, value);

    return SL_E_VALUE_NOT_FOUND;
}

/* Keys can't be checked, so they don't give any right: products stay unlicensed. */
HRESULT WINAPI SLInstallProofOfPurchase(HSLC handle, LPCWSTR algorithm, LPCWSTR key, UINT size, BYTE *data, SLID *id)
{
    DWORD hash = 0x811c9dc5;
    UINT i;

    FIXME("(%p %s %p %u %p %p) product key is ignored\n", handle, debugstr_w(algorithm), key, size, data, id);

    if (!algorithm || !key || !id) return E_INVALIDARG;
    memset(id, 0, sizeof(*id));
    for (i = 0; key[i]; i++)
    {
        hash = (hash ^ key[i]) * 0x01000193;
        ((BYTE *)id)[i % sizeof(*id)] ^= hash >> 24;
    }
    return S_OK;
}

HRESULT WINAPI SLUninstallProofOfPurchase(HSLC handle, const SLID *id)
{
    TRACE("(%p %s)\n", handle, wine_dbgstr_guid(id));

    return id ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI SLGetPKeyId(HSLC handle, LPCWSTR algorithm, LPCWSTR key, UINT size, const BYTE *data, SLID *id)
{
    TRACE("(%p %s %p %u %p %p)\n", handle, debugstr_w(algorithm), key, size, data, id);

    return SL_E_PKEY_NOT_INSTALLED;
}

HRESULT WINAPI SLGenerateOfflineInstallationId(HSLC handle, const SLID *sku, WCHAR **id)
{
    TRACE("(%p %s %p)\n", handle, wine_dbgstr_guid(sku), id);

    return SL_E_PKEY_NOT_INSTALLED;
}

HRESULT WINAPI SLLoadApplicationPolicies(const SLID *app, const SLID *product, DWORD flags, HANDLE *context)
{
    FIXME("(%s %s %lx %p) stub\n", wine_dbgstr_guid(app), wine_dbgstr_guid(product), flags, context);

    return SL_E_RIGHT_NOT_CONSUMED;
}

HRESULT WINAPI SLUnloadApplicationPolicies(HANDLE context, DWORD flags)
{
    TRACE("(%p %lx)\n", context, flags);

    return E_INVALIDARG;
}

HRESULT WINAPI SLGetApplicationPolicy(HANDLE context, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    TRACE("(%p %s %p %p %p)\n", context, debugstr_w(name), type, size, value);

    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLSetAuthenticationData(HSLC handle, UINT size, const BYTE *data)
{
    FIXME("(%p %u %p) stub\n", handle, size, data);

    return E_NOTIMPL;
}

HRESULT WINAPI SLGetAuthenticationResult(HSLC handle, UINT *size, BYTE **data)
{
    FIXME("(%p %p %p) stub\n", handle, size, data);

    return E_NOTIMPL;
}

HRESULT WINAPI SLConsumeRight(HSLC handle, const SLID *app, const SLID *product, LPCWSTR name, void *reserved)
{
    TRACE("(%p %s %s %s %p)\n", handle, wine_dbgstr_guid(app), wine_dbgstr_guid(product), debugstr_w(name), reserved);

    if (!app) return E_INVALIDARG;
    return SL_E_RIGHT_NOT_GRANTED;
}

HRESULT WINAPI SLGetPolicyInformation(HSLC handle, LPCWSTR name, SLDATATYPE *type, UINT *size, BYTE **value)
{
    TRACE("(%p %s %p %p %p)\n", handle, debugstr_w(name), type, size, value);

    return SL_E_RIGHT_NOT_CONSUMED;
}

HRESULT WINAPI SLGetPolicyInformationDWORD(HSLC handle, LPCWSTR name, DWORD *value)
{
    TRACE("(%p %s %p)\n", handle, debugstr_w(name), value);

    return SL_E_RIGHT_NOT_CONSUMED;
}

HRESULT WINAPI SLGetLicensingStatusInformation(HSLC handle, const SLID *app, const SLID *product,
                                               LPCWSTR name, UINT *count, SL_LICENSING_STATUS **status)
{
    struct id_list list;
    HRESULT hr;
    UINT i;

    TRACE("(%p %s %s %s %p %p)\n", handle, wine_dbgstr_guid(app), wine_dbgstr_guid(product),
          debugstr_w(name), count, status);

    if (!count || !status) return E_INVALIDARG;
    if (FAILED(hr = query_licenses(app, product, NULL, SL_ID_PRODUCT_SKU, &list))) return hr;
    if (!list.count) return SL_E_RIGHT_NOT_CONSUMED;

    if ((*status = LocalAlloc(LMEM_ZEROINIT, list.count * sizeof(**status))))
    {
        for (i = 0; i < list.count; i++)
        {
            (*status)[i].SkuId = list.ids[i];
            (*status)[i].eStatus = SL_LICENSING_STATUS_UNLICENSED;
            (*status)[i].hrReason = SL_E_PKEY_NOT_INSTALLED;
        }
        *count = list.count;
    }
    else hr = E_OUTOFMEMORY;
    LocalFree(list.ids);
    return hr;
}

HRESULT WINAPI SLOpen(HSLC *handle)
{
    FIXME("(%p) stub\n", handle );

    if (!handle)
        return E_INVALIDARG;

    *handle = (HSLC)0xdeadbeef;

    return S_OK;
}

HRESULT WINAPI SLClose(HSLC handle)
{
    FIXME("(%p) stub\n", handle );

    return S_OK;
}

HRESULT WINAPI SLPersistApplicationPolicies(const SLID *app, const SLID *product, DWORD flags)
{
    FIXME("(%s,%s,%lx) stub\n", wine_dbgstr_guid(app), wine_dbgstr_guid(product), flags);

    if (!app)
        return E_INVALIDARG;

    return S_OK;
}
