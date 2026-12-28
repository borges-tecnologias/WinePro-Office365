/*
 * Copyright 2007 Robert Shearman for CodeWeavers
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

#define COBJMACROS
#define CONST_VTABLE

#include <wine/test.h>
#include <stdarg.h>
#include <stddef.h>

#include "windef.h"
#include "winbase.h"
#include "ole2.h"
#include "urlmon.h"
#include "wininet.h"

#define DEFINE_EXPECT(func) \
    static BOOL expect_ ## func = FALSE, called_ ## func = FALSE

#define SET_EXPECT(func) \
    expect_ ## func = TRUE

#define CHECK_EXPECT(func) \
    do { \
        ok(expect_ ##func, "unexpected call " #func "\n"); \
        expect_ ## func = FALSE; \
        called_ ## func = TRUE; \
    }while(0)

#define CHECK_EXPECT2(func) \
    do { \
        ok(expect_ ##func, "unexpected call " #func "\n"); \
        called_ ## func = TRUE; \
    }while(0)

#define CHECK_CALLED(func) \
    do { \
        ok(called_ ## func, "expected " #func "\n"); \
        expect_ ## func = called_ ## func = FALSE; \
    }while(0)

#define CHECK_NOT_CALLED(func) \
    do { \
        ok(!called_ ## func, "unexpected " #func "\n"); \
        expect_ ## func = called_ ## func = FALSE; \
    }while(0)

#define CLEAR_CALLED(func) \
    expect_ ## func = called_ ## func = FALSE

DEFINE_EXPECT(QueryInterface_IServiceProvider);
DEFINE_EXPECT(OnStartBinding);
DEFINE_EXPECT(OnProgress_SENDINGREQUEST);
DEFINE_EXPECT(OnProgress_MIMETYPEAVAILABLE);
DEFINE_EXPECT(OnProgress_BEGINDOWNLOADDATA);
DEFINE_EXPECT(OnProgress_ENDDOWNLOADDATA);
DEFINE_EXPECT(OnStopBinding);
DEFINE_EXPECT(OnDataAvailable);
DEFINE_EXPECT(GetBindInfo);

static const CHAR wszIndexHtmlA[] = "index.html";
static WCHAR INDEX_HTML[MAX_PATH];
static const char szHtmlDoc[] = "<HTML></HTML>";

static HRESULT WINAPI statusclb_QueryInterface(IBindStatusCallback *iface, REFIID riid, void **ppv)
{
    if (IsEqualGUID(&IID_IBindStatusCallback, riid) ||
        IsEqualGUID(&IID_IUnknown, riid))
    {
        *ppv = iface;
        return S_OK;
    }
    else if (IsEqualGUID(&IID_IServiceProvider, riid))
    {
        CHECK_EXPECT(QueryInterface_IServiceProvider);
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI statusclb_AddRef(IBindStatusCallback *iface)
{
    return 2;
}

static ULONG WINAPI statusclb_Release(IBindStatusCallback *iface)
{
    return 1;
}

static HRESULT WINAPI statusclb_OnStartBinding(IBindStatusCallback *iface, DWORD dwReserved,
                                               IBinding *pib)
{
    HRESULT hres;
    IMoniker *mon;

    CHECK_EXPECT(OnStartBinding);

    ok(pib != NULL, "pib should not be NULL\n");

    hres = IBinding_QueryInterface(pib, &IID_IMoniker, (void**)&mon);
    ok(hres == E_NOINTERFACE, "IBinding should not have IMoniker interface\n");
    if(SUCCEEDED(hres))
        IMoniker_Release(mon);

    return S_OK;
}

static HRESULT WINAPI statusclb_GetPriority(IBindStatusCallback *iface, LONG *pnPriority)
{
    ok(0, "unexpected call\n");
    return E_NOTIMPL;
}

static HRESULT WINAPI statusclb_OnLowResource(IBindStatusCallback *iface, DWORD reserved)
{
    ok(0, "unexpected call\n");
    return E_NOTIMPL;
}

static HRESULT WINAPI statusclb_OnProgress(IBindStatusCallback *iface, ULONG ulProgress,
                                           ULONG ulProgressMax, ULONG ulStatusCode, LPCWSTR szStatusText)
{
    switch(ulStatusCode) {
        case BINDSTATUS_SENDINGREQUEST:
            CHECK_EXPECT(OnProgress_SENDINGREQUEST);
            break;
        case BINDSTATUS_MIMETYPEAVAILABLE:
            CHECK_EXPECT(OnProgress_MIMETYPEAVAILABLE);
            break;
        case BINDSTATUS_BEGINDOWNLOADDATA:
            CHECK_EXPECT(OnProgress_BEGINDOWNLOADDATA);
            ok(szStatusText != NULL, "szStatusText == NULL\n");
            break;
        case BINDSTATUS_ENDDOWNLOADDATA:
            CHECK_EXPECT(OnProgress_ENDDOWNLOADDATA);
            ok(szStatusText != NULL, "szStatusText == NULL\n");
            break;
        case BINDSTATUS_CACHEFILENAMEAVAILABLE:
            ok(szStatusText != NULL, "szStatusText == NULL\n");
            break;
        case BINDSTATUS_CONNECTING:
        case BINDSTATUS_FINDINGRESOURCE:
        case BINDSTATUS_DOWNLOADINGDATA:
            ok(0, "unexpected code %ld\n", ulStatusCode);
            break;
        default:
            todo_wine { ok(0, "unexpected code %ld\n", ulStatusCode); }
    };
    return S_OK;
}

static HRESULT WINAPI statusclb_OnStopBinding(IBindStatusCallback *iface, HRESULT hresult, LPCWSTR szError)
{
    CHECK_EXPECT(OnStopBinding);

    /* ignore DNS failure */
    if (hresult != HRESULT_FROM_WIN32(ERROR_INTERNET_NAME_NOT_RESOLVED))
    {
        ok(SUCCEEDED(hresult), "Download failed: %08lx\n", hresult);
        ok(szError == NULL, "szError should be NULL\n");
    }

    return S_OK;
}

static HRESULT WINAPI statusclb_GetBindInfo(IBindStatusCallback *iface, DWORD *grfBINDF, BINDINFO *pbindinfo)
{
    DWORD cbSize;

    CHECK_EXPECT(GetBindInfo);

    *grfBINDF = BINDF_ASYNCHRONOUS | BINDF_ASYNCSTORAGE | BINDF_PULLDATA;
    cbSize = pbindinfo->cbSize;
    memset(pbindinfo, 0, cbSize);
    pbindinfo->cbSize = cbSize;

    return S_OK;
}

static HRESULT WINAPI statusclb_OnDataAvailable(IBindStatusCallback *iface, DWORD grfBSCF,
                                                DWORD dwSize, FORMATETC* pformatetc, STGMEDIUM* pstgmed)
{
    HRESULT hres;
    DWORD read;
    BYTE buf[512];

    CHECK_EXPECT2(OnDataAvailable);

    if (0)
    {
        /* FIXME: Uncomment after removing BindToStorage hack. */
        ok(pformatetc != NULL, "pformatetc == NULL\n");
        if(pformatetc) {
            ok(pformatetc->cfFormat == 0xc02d, "clipformat=%x\n", pformatetc->cfFormat);
            ok(pformatetc->ptd == NULL, "ptd = %p\n", pformatetc->ptd);
            ok(pformatetc->dwAspect == 1, "dwAspect=%lu\n", pformatetc->dwAspect);
            ok(pformatetc->lindex == -1, "lindex=%ld\n", pformatetc->lindex);
            ok(pformatetc->tymed == TYMED_ISTREAM, "tymed=%lu\n", pformatetc->tymed);
        }

        ok(pstgmed != NULL, "stgmeg == NULL\n");
        if(pstgmed) {
            ok(pstgmed->tymed == TYMED_ISTREAM, "tymed=%lu\n", pstgmed->tymed);
            ok(pstgmed->pstm != NULL, "pstm == NULL\n");
            ok(pstgmed->pUnkForRelease != NULL, "pUnkForRelease == NULL\n");
        }
    }

    if(pstgmed->pstm) {
        do hres = IStream_Read(pstgmed->pstm, buf, 512, &read);
        while(hres == S_OK);
        ok(hres == S_FALSE || hres == E_PENDING, "IStream_Read returned %08lx\n", hres);
    }

    return S_OK;
}

static HRESULT WINAPI statusclb_OnObjectAvailable(IBindStatusCallback *iface, REFIID riid, IUnknown *punk)
{
    ok(0, "unexpected call\n");
    return E_NOTIMPL;
}

static const IBindStatusCallbackVtbl BindStatusCallbackVtbl = {
    statusclb_QueryInterface,
    statusclb_AddRef,
    statusclb_Release,
    statusclb_OnStartBinding,
    statusclb_GetPriority,
    statusclb_OnLowResource,
    statusclb_OnProgress,
    statusclb_OnStopBinding,
    statusclb_GetBindInfo,
    statusclb_OnDataAvailable,
    statusclb_OnObjectAvailable
};

static IBindStatusCallback BindStatusCallback = { &BindStatusCallbackVtbl };

static void set_file_url(char *path)
{
    char INDEX_HTML_A[MAX_PATH];

    lstrcpyA(INDEX_HTML_A, "file:///");
    lstrcatA(INDEX_HTML_A, path);
    MultiByteToWideChar(CP_ACP, 0, INDEX_HTML_A, -1, INDEX_HTML, MAX_PATH);
}

static void create_file(void)
{
    HANDLE file;
    DWORD size;
    CHAR path[MAX_PATH];

    file = CreateFileA(wszIndexHtmlA, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    ok(file != INVALID_HANDLE_VALUE, "CreateFile failed\n");
    if(file == INVALID_HANDLE_VALUE)
        return;

    WriteFile(file, szHtmlDoc, sizeof(szHtmlDoc)-1, &size, NULL);
    CloseHandle(file);

    GetCurrentDirectoryA(MAX_PATH, path);
    lstrcatA(path, "\\");
    lstrcatA(path, wszIndexHtmlA);
    set_file_url(path);
}

static void test_URLOpenBlockingStreamW(void)
{
    HRESULT hr;
    IStream *pStream = NULL;
    char buffer[256];

    hr = URLOpenBlockingStreamW(NULL, NULL, &pStream, 0, &BindStatusCallback);
    ok(hr == E_INVALIDARG, "URLOpenBlockingStreamW should have failed with E_INVALIDARG instead of 0x%08lx\n", hr);
    if (0)  /* crashes on Win2k */
    {
        hr = URLOpenBlockingStreamW(NULL, INDEX_HTML, NULL, 0, &BindStatusCallback);
        ok(hr == E_INVALIDARG, "URLOpenBlockingStreamW should have failed with E_INVALIDARG instead of 0x%08lx\n", hr);
    }

    SET_EXPECT(GetBindInfo);
    SET_EXPECT(QueryInterface_IServiceProvider);
    SET_EXPECT(OnStartBinding);
    SET_EXPECT(OnProgress_SENDINGREQUEST);
    SET_EXPECT(OnProgress_MIMETYPEAVAILABLE);
    SET_EXPECT(OnProgress_BEGINDOWNLOADDATA);
    SET_EXPECT(OnProgress_ENDDOWNLOADDATA);
    SET_EXPECT(OnStopBinding);

    hr = URLOpenBlockingStreamW(NULL, INDEX_HTML, &pStream, 0, &BindStatusCallback);
    ok(hr == S_OK, "URLOpenBlockingStreamW failed with error 0x%08lx\n", hr);

    CHECK_CALLED(GetBindInfo);
    todo_wine CHECK_CALLED(QueryInterface_IServiceProvider);
    CHECK_CALLED(OnStartBinding);
    CHECK_CALLED(OnProgress_SENDINGREQUEST);
    CHECK_CALLED(OnProgress_MIMETYPEAVAILABLE);
    CHECK_CALLED(OnProgress_BEGINDOWNLOADDATA);
    CHECK_CALLED(OnProgress_ENDDOWNLOADDATA);
    CHECK_CALLED(OnStopBinding);

    ok(pStream != NULL, "pStream is NULL\n");
    if(pStream)
    {
        buffer[0] = 0;
        hr = IStream_Read(pStream, buffer, sizeof(buffer), NULL);
        ok(hr == S_OK, "IStream_Read failed with error 0x%08lx\n", hr);
        ok(!memcmp(buffer, szHtmlDoc, sizeof(szHtmlDoc)-1), "read data differs from file\n");

        IStream_Release(pStream);
    }

    hr = URLOpenBlockingStreamW(NULL, INDEX_HTML, &pStream, 0, NULL);
    ok(hr == S_OK, "URLOpenBlockingStreamW failed with error 0x%08lx\n", hr);

    ok(pStream != NULL, "pStream is NULL\n");
    if(pStream)
    {
        buffer[0] = 0;
        hr = IStream_Read(pStream, buffer, sizeof(buffer), NULL);
        ok(hr == S_OK, "IStream_Read failed with error 0x%08lx\n", hr);
        ok(!memcmp(buffer, szHtmlDoc, sizeof(szHtmlDoc)-1), "read data differs from file\n");

        IStream_Release(pStream);
    }
}

static void test_URLOpenStreamW(void)
{
    HRESULT hr;

    hr = URLOpenStreamW(NULL, NULL, 0, &BindStatusCallback);
    ok(hr == E_INVALIDARG, "URLOpenStreamW should have failed with E_INVALIDARG instead of 0x%08lx\n", hr);

    SET_EXPECT(GetBindInfo);
    SET_EXPECT(QueryInterface_IServiceProvider);
    SET_EXPECT(OnStartBinding);
    SET_EXPECT(OnProgress_SENDINGREQUEST);
    SET_EXPECT(OnProgress_MIMETYPEAVAILABLE);
    SET_EXPECT(OnProgress_BEGINDOWNLOADDATA);
    SET_EXPECT(OnProgress_ENDDOWNLOADDATA);
    SET_EXPECT(OnDataAvailable);
    SET_EXPECT(OnStopBinding);

    hr = URLOpenStreamW(NULL, INDEX_HTML, 0, &BindStatusCallback);
    ok(hr == S_OK, "URLOpenStreamW failed with error 0x%08lx\n", hr);

    CHECK_CALLED(GetBindInfo);
    todo_wine CHECK_CALLED(QueryInterface_IServiceProvider);
    CHECK_CALLED(OnStartBinding);
    CHECK_CALLED(OnProgress_SENDINGREQUEST);
    CHECK_CALLED(OnProgress_MIMETYPEAVAILABLE);
    CHECK_CALLED(OnProgress_BEGINDOWNLOADDATA);
    CHECK_CALLED(OnProgress_ENDDOWNLOADDATA);
    CHECK_CALLED(OnDataAvailable);
    CHECK_CALLED(OnStopBinding);

    hr = URLOpenStreamW(NULL, INDEX_HTML, 0, NULL);
    ok(hr == S_OK, "URLOpenStreamW failed with error 0x%08lx\n", hr);
}

/* A MIME filter that, like the one from MS Office, only drops its references when it's destroyed. */
static IInternetProtocol *filtered_protocol;
static IInternetProtocolSink *filtered_sink;
static LONG filter_ref;

static ULONG filter_addref(void)
{
    return InterlockedIncrement(&filter_ref);
}

static ULONG filter_release(void)
{
    ULONG ref = InterlockedDecrement(&filter_ref);

    if(!ref) {
        if(filtered_sink)
            IInternetProtocolSink_Release(filtered_sink);
        if(filtered_protocol)
            IInternetProtocol_Release(filtered_protocol);
        filtered_sink = NULL;
        filtered_protocol = NULL;
    }
    return ref;
}

static HRESULT filter_qi(REFIID riid, void **ppv);

static HRESULT WINAPI FilterSink_QueryInterface(IInternetProtocolSink *iface, REFIID riid, void **ppv)
{
    return filter_qi(riid, ppv);
}

static ULONG WINAPI FilterSink_AddRef(IInternetProtocolSink *iface)
{
    return filter_addref();
}

static ULONG WINAPI FilterSink_Release(IInternetProtocolSink *iface)
{
    return filter_release();
}

static HRESULT WINAPI FilterSink_Switch(IInternetProtocolSink *iface, PROTOCOLDATA *data)
{
    return IInternetProtocolSink_Switch(filtered_sink, data);
}

static HRESULT WINAPI FilterSink_ReportProgress(IInternetProtocolSink *iface, ULONG code, const WCHAR *text)
{
    return IInternetProtocolSink_ReportProgress(filtered_sink, code, text);
}

static HRESULT WINAPI FilterSink_ReportData(IInternetProtocolSink *iface, DWORD bscf, ULONG progress, ULONG max)
{
    return IInternetProtocolSink_ReportData(filtered_sink, bscf, progress, max);
}

static HRESULT WINAPI FilterSink_ReportResult(IInternetProtocolSink *iface, HRESULT result, DWORD error, const WCHAR *str)
{
    return IInternetProtocolSink_ReportResult(filtered_sink, result, error, str);
}

static const IInternetProtocolSinkVtbl FilterSinkVtbl = {
    FilterSink_QueryInterface,
    FilterSink_AddRef,
    FilterSink_Release,
    FilterSink_Switch,
    FilterSink_ReportProgress,
    FilterSink_ReportData,
    FilterSink_ReportResult
};

static IInternetProtocolSink filter_sink = { &FilterSinkVtbl };

static HRESULT WINAPI Filter_QueryInterface(IInternetProtocol *iface, REFIID riid, void **ppv)
{
    return filter_qi(riid, ppv);
}

static ULONG WINAPI Filter_AddRef(IInternetProtocol *iface)
{
    return filter_addref();
}

static ULONG WINAPI Filter_Release(IInternetProtocol *iface)
{
    return filter_release();
}

static HRESULT WINAPI Filter_Start(IInternetProtocol *iface, const WCHAR *url, IInternetProtocolSink *sink,
        IInternetBindInfo *bind_info, DWORD flags, HANDLE_PTR reserved)
{
    PROTOCOLFILTERDATA *data = (PROTOCOLFILTERDATA *)reserved;

    filtered_protocol = data->pProtocol;
    IInternetProtocol_AddRef(filtered_protocol);
    filtered_sink = sink;
    IInternetProtocolSink_AddRef(filtered_sink);
    return S_OK;
}

static HRESULT WINAPI Filter_Continue(IInternetProtocol *iface, PROTOCOLDATA *data)
{
    return IInternetProtocol_Continue(filtered_protocol, data);
}

static HRESULT WINAPI Filter_Abort(IInternetProtocol *iface, HRESULT reason, DWORD options)
{
    return IInternetProtocol_Abort(filtered_protocol, reason, options);
}

static HRESULT WINAPI Filter_Terminate(IInternetProtocol *iface, DWORD options)
{
    return IInternetProtocol_Terminate(filtered_protocol, options);
}

static HRESULT WINAPI Filter_Suspend(IInternetProtocol *iface)
{
    return E_NOTIMPL;
}

static HRESULT WINAPI Filter_Resume(IInternetProtocol *iface)
{
    return E_NOTIMPL;
}

static HRESULT WINAPI Filter_Read(IInternetProtocol *iface, void *buf, ULONG size, ULONG *read)
{
    return IInternetProtocol_Read(filtered_protocol, buf, size, read);
}

static HRESULT WINAPI Filter_Seek(IInternetProtocol *iface, LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *pos)
{
    return E_NOTIMPL;
}

static HRESULT WINAPI Filter_LockRequest(IInternetProtocol *iface, DWORD options)
{
    return IInternetProtocol_LockRequest(filtered_protocol, options);
}

static HRESULT WINAPI Filter_UnlockRequest(IInternetProtocol *iface)
{
    return IInternetProtocol_UnlockRequest(filtered_protocol);
}

static const IInternetProtocolVtbl FilterVtbl = {
    Filter_QueryInterface,
    Filter_AddRef,
    Filter_Release,
    Filter_Start,
    Filter_Continue,
    Filter_Abort,
    Filter_Terminate,
    Filter_Suspend,
    Filter_Resume,
    Filter_Read,
    Filter_Seek,
    Filter_LockRequest,
    Filter_UnlockRequest
};

static IInternetProtocol filter = { &FilterVtbl };

static HRESULT filter_qi(REFIID riid, void **ppv)
{
    if(IsEqualGUID(riid, &IID_IInternetProtocolSink))
        *ppv = &filter_sink;
    else if(IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IInternetProtocolRoot)
            || IsEqualGUID(riid, &IID_IInternetProtocol))
        *ppv = &filter;
    else {
        *ppv = NULL;
        return E_NOINTERFACE;
    }

    filter_addref();
    return S_OK;
}

static HRESULT WINAPI FilterCF_QueryInterface(IClassFactory *iface, REFIID riid, void **ppv)
{
    if(IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IClassFactory)) {
        *ppv = iface;
        return S_OK;
    }

    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI FilterCF_AddRef(IClassFactory *iface)
{
    return 2;
}

static ULONG WINAPI FilterCF_Release(IClassFactory *iface)
{
    return 1;
}

static HRESULT WINAPI FilterCF_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID riid, void **ppv)
{
    return filter_qi(riid, ppv);
}

static HRESULT WINAPI FilterCF_LockServer(IClassFactory *iface, BOOL lock)
{
    return S_OK;
}

static const IClassFactoryVtbl FilterCFVtbl = {
    FilterCF_QueryInterface,
    FilterCF_AddRef,
    FilterCF_Release,
    FilterCF_CreateInstance,
    FilterCF_LockServer
};

static IClassFactory filter_cf = { &FilterCFVtbl };

static void test_mime_filter_release(void)
{
    IInternetSession *session;
    IStream *stream = NULL;
    char buffer[256];
    HRESULT hr;
    BOOL ret;

    hr = CoInternetGetSession(0, &session, 0);
    ok(hr == S_OK, "CoInternetGetSession failed with error 0x%08lx\n", hr);
    hr = IInternetSession_RegisterMimeFilter(session, &filter_cf, &IID_NULL, L"text/html");
    ok(hr == S_OK, "RegisterMimeFilter failed with error 0x%08lx\n", hr);

    hr = URLOpenBlockingStreamW(NULL, INDEX_HTML, &stream, 0, NULL);
    ok(hr == S_OK, "URLOpenBlockingStreamW failed with error 0x%08lx\n", hr);
    ok(filter_ref > 0, "the filter is not used\n");

    buffer[0] = 0;
    hr = IStream_Read(stream, buffer, sizeof(buffer), NULL);
    ok(hr == S_OK, "IStream_Read failed with error 0x%08lx\n", hr);
    ok(!memcmp(buffer, szHtmlDoc, sizeof(szHtmlDoc)-1), "read data differs from file\n");
    IStream_Release(stream);

    ok(!filter_ref, "the filter is leaked, ref %ld\n", filter_ref);
    ret = DeleteFileA(wszIndexHtmlA);
    ok(ret, "the file is still open, error %lu\n", GetLastError());

    hr = IInternetSession_UnregisterMimeFilter(session, &filter_cf, L"text/html");
    ok(hr == S_OK, "UnregisterMimeFilter failed with error 0x%08lx\n", hr);
    IInternetSession_Release(session);
}

START_TEST(stream)
{
    if(!GetProcAddress(GetModuleHandleA("urlmon.dll"), "CompareSecurityIds")) {
        win_skip("Too old IE\n");
        return;
    }

    create_file();
    test_URLOpenBlockingStreamW();
    test_URLOpenStreamW();
    test_mime_filter_release();
    DeleteFileA(wszIndexHtmlA);
}
