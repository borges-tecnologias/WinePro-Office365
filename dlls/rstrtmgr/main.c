/*
 * Copyright 2010 Louis Lenders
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
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winver.h"
#include "winsvc.h"
#include "psapi.h"
#include "objbase.h"
#include "restartmanager.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rstrtmgr);

#define MAX_SESSIONS 64
#define SHUTDOWN_TIMEOUT 30000

struct filter
{
    WCHAR *file;
    WCHAR *service;
    RM_UNIQUE_PROCESS process;
    RM_FILTER_ACTION action;
};

struct app
{
    RM_PROCESS_INFO info;
    WCHAR path[MAX_PATH];
    BOOL no_shutdown;
    BOOL no_restart;
};

struct session
{
    BOOL used;
    WCHAR **files;                 /* sorted full paths */
    UINT file_count;
    WCHAR **services;
    UINT service_count;
    RM_UNIQUE_PROCESS *processes;
    UINT process_count;
    struct filter *filters;
    UINT filter_count;
    struct app *stopped;           /* applications closed by RmShutdown */
    UINT stopped_count;
};

/* shortcut: one lock for all the sessions, also held while RmShutdown waits. Use one lock per session if a
 * process ever needs to work with several sessions at the same time. */
static CRITICAL_SECTION session_cs;
static CRITICAL_SECTION_DEBUG session_cs_debug =
{
    0, 0, &session_cs,
    { &session_cs_debug.ProcessLocksList, &session_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": session_cs") }
};
static CRITICAL_SECTION session_cs = { &session_cs_debug, -1, 0, 0, 0, 0 };

static struct session sessions[MAX_SESSIONS];

/* Returns the session with session_cs held. */
static struct session *grab_session(DWORD handle)
{
    EnterCriticalSection(&session_cs);
    if (handle < MAX_SESSIONS && sessions[handle].used) return &sessions[handle];
    LeaveCriticalSection(&session_cs);
    return NULL;
}

static void release_session(void)
{
    LeaveCriticalSection(&session_cs);
}

static void free_strings(WCHAR **strings, UINT count)
{
    while (count) free(strings[--count]);
    free(strings);
}

static int __cdecl compare_paths(const void *a, const void *b)
{
    return wcsicmp(*(WCHAR * const *)a, *(WCHAR * const *)b);
}

static BOOL is_registered_file(const struct session *session, const WCHAR *path)
{
    return session->file_count &&
           bsearch(&path, session->files, session->file_count, sizeof(*session->files), compare_paths);
}

static WCHAR *get_full_path(const WCHAR *path)
{
    DWORD len = GetFullPathNameW(path, 0, NULL, NULL);
    WCHAR *ret;

    if (!len || !(ret = malloc(len * sizeof(WCHAR)))) return NULL;
    GetFullPathNameW(path, len, ret, NULL);
    return ret;
}

static BOOL same_process(const RM_UNIQUE_PROCESS *a, const RM_UNIQUE_PROCESS *b)
{
    return a->dwProcessId == b->dwProcessId && !CompareFileTime(&a->ProcessStartTime, &b->ProcessStartTime);
}

static ENUM_SERVICE_STATUS_PROCESSW *get_running_services(DWORD *count)
{
    ENUM_SERVICE_STATUS_PROCESSW *ret = NULL;
    DWORD size = 0, needed = 0;
    SC_HANDLE manager;

    *count = 0;
    if (!(manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE))) return NULL;
    while (!EnumServicesStatusExW(manager, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, (BYTE *)ret,
                                  size, &needed, count, NULL, NULL))
    {
        *count = 0;
        free(ret);
        ret = NULL;
        if (GetLastError() != ERROR_MORE_DATA) break;
        size += needed;
        if (!(ret = malloc(size))) break;
    }
    CloseServiceHandle(manager);
    return ret;
}

/* shortcut: only finds the files that a process runs or has loaded as a module, a file that is just open is
 * not detected. That needs NtQueryInformationFile(FileProcessIdsUsingFileInformation) in the server. */
static BOOL process_uses_files(const struct session *session, HANDLE process, const WCHAR *image)
{
    HMODULE modules[1024];
    WCHAR path[MAX_PATH];
    DWORD i, size;

    if (!session->file_count) return FALSE;
    if (is_registered_file(session, image)) return TRUE;
    if (!EnumProcessModulesEx(process, modules, sizeof(modules), &size, LIST_MODULES_ALL)) return FALSE;
    size = min(size, sizeof(modules));
    for (i = 0; i < size / sizeof(*modules); i++)
    {
        if (GetModuleFileNameExW(process, modules[i], path, ARRAY_SIZE(path)) && is_registered_file(session, path))
            return TRUE;
    }
    return FALSE;
}

static void get_app_name(const WCHAR *path, WCHAR *name)
{
    struct { WORD language, codepage; } *translation;
    const WCHAR *str = NULL, *ptr;
    WCHAR query[64];
    void *data = NULL;
    DWORD size;
    UINT len;

    if ((size = GetFileVersionInfoSizeW(path, NULL)) && (data = malloc(size)) &&
        GetFileVersionInfoW(path, 0, size, data) &&
        VerQueryValueW(data, L"\\VarFileInfo\\Translation", (void **)&translation, &len) &&
        len >= sizeof(*translation))
    {
        swprintf(query, ARRAY_SIZE(query), L"\\StringFileInfo\\%04x%04x\\FileDescription",
                 translation->language, translation->codepage);
        if (!VerQueryValueW(data, query, (void **)&str, &len) || !len) str = NULL;
    }
    if (!str || !*str)
    {
        ptr = wcsrchr(path, '\\');
        str = ptr ? ptr + 1 : path;
    }
    lstrcpynW(name, str, CCH_RM_MAX_APP_NAME + 1);
    free(data);
}

struct window_list
{
    DWORD pid;
    HWND *windows;
    UINT count;
    BOOL visible;
};

static BOOL CALLBACK enum_windows_proc(HWND hwnd, LPARAM lparam)
{
    struct window_list *list = (struct window_list *)lparam;
    HWND *windows;
    DWORD pid;

    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != list->pid) return TRUE;
    if (!(windows = realloc(list->windows, (list->count + 1) * sizeof(*windows)))) return FALSE;
    list->windows = windows;
    list->windows[list->count++] = hwnd;
    if (IsWindowVisible(hwnd) && !GetWindow(hwnd, GW_OWNER)) list->visible = TRUE;
    return TRUE;
}

static void get_process_windows(DWORD pid, struct window_list *list)
{
    memset(list, 0, sizeof(*list));
    list->pid = pid;
    EnumWindows(enum_windows_proc, (LPARAM)list);
}

static void apply_filters(const struct session *session, struct app *app)
{
    UINT i;

    for (i = 0; i < session->filter_count; i++)
    {
        const struct filter *filter = &session->filters[i];

        if (filter->file ? wcsicmp(filter->file, app->path) :
            filter->service ? wcsicmp(filter->service, app->info.strServiceShortName) :
            !same_process(&filter->process, &app->info.Process)) continue;
        if (filter->action & RmNoShutdown) app->no_shutdown = TRUE;
        if (filter->action & RmNoRestart) app->no_restart = TRUE;
    }
    if (app->no_shutdown) app->info.AppStatus |= RmStatusShutdownMasked;
    if (app->no_restart) app->info.AppStatus |= RmStatusRestartMasked;
}

static DWORD get_affected_apps(const struct session *session, struct app **ret_apps, UINT *ret_count)
{
    ENUM_SERVICE_STATUS_PROCESSW *services;
    DWORD service_count, *pids = NULL, size = 0, needed, i, j, ret = ERROR_SUCCESS;
    struct app *apps = NULL, *new_apps;
    UINT count = 0;

    *ret_apps = NULL;
    *ret_count = 0;

    do
    {
        free(pids);
        size += 4096;
        if (!(pids = malloc(size))) return ERROR_OUTOFMEMORY;
        if (!EnumProcesses(pids, size, &needed))
        {
            ret = GetLastError();
            free(pids);
            return ret;
        }
    } while (needed == size);

    services = get_running_services(&service_count);

    for (i = 0; i < needed / sizeof(*pids); i++)
    {
        const WCHAR *service = NULL;
        FILETIME exit, kernel, user;
        struct window_list windows;
        struct app app = {0};
        HANDLE process;
        BOOL affected;

        if (!(process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | SYNCHRONIZE, FALSE, pids[i]))) continue;
        size = ARRAY_SIZE(app.path);
        if (!QueryFullProcessImageNameW(process, 0, app.path, &size) ||
            !GetProcessTimes(process, &app.info.Process.ProcessStartTime, &exit, &kernel, &user) ||
            WaitForSingleObject(process, 0) != WAIT_TIMEOUT)
        {
            CloseHandle(process);
            continue;
        }
        app.info.Process.dwProcessId = pids[i];

        for (j = 0; j < service_count && !service; j++)
            if (services[j].ServiceStatusProcess.dwProcessId == pids[i]) service = services[j].lpServiceName;

        affected = process_uses_files(session, process, app.path);
        for (j = 0; j < session->process_count && !affected; j++)
            affected = same_process(&session->processes[j], &app.info.Process);
        for (j = 0; j < session->service_count && !affected; j++)
            affected = service && !wcsicmp(session->services[j], service);
        CloseHandle(process);
        if (!affected) continue;

        get_app_name(app.path, app.info.strAppName);
        app.info.AppStatus = RmStatusRunning;
        if (!ProcessIdToSessionId(pids[i], &app.info.TSSessionID)) app.info.TSSessionID = RM_INVALID_TS_SESSION;
        if (service)
        {
            lstrcpynW(app.info.strServiceShortName, service, ARRAY_SIZE(app.info.strServiceShortName));
            app.info.ApplicationType = RmService;
            app.info.bRestartable = TRUE;
        }
        else
        {
            get_process_windows(pids[i], &windows);
            if (windows.count) app.info.ApplicationType = windows.visible ? RmMainWindow : RmOtherWindow;
            free(windows.windows);
        }
        apply_filters(session, &app);

        TRACE("%s pid %lu type %u service %s\n", debugstr_w(app.path), pids[i], app.info.ApplicationType,
              debugstr_w(service));

        if (!(new_apps = realloc(apps, (count + 1) * sizeof(*apps))))
        {
            ret = ERROR_OUTOFMEMORY;
            break;
        }
        apps = new_apps;
        apps[count++] = app;
    }

    free(services);
    free(pids);
    if (ret)
    {
        free(apps);
        return ret;
    }
    *ret_apps = apps;
    *ret_count = count;
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmGetList (rstrtmgr.@)
 *
 * Retrieve the list of all applications and services using resources registered with the Restart Manager session
 */
DWORD WINAPI RmGetList(DWORD dwSessionHandle, UINT *pnProcInfoNeeded, UINT *pnProcInfo,
                                      RM_PROCESS_INFO rgAffectedApps[], LPDWORD lpdwRebootReasons)
{
    struct session *session;
    struct app *apps;
    UINT i, count;
    DWORD ret;

    TRACE("%lu, %p, %p, %p, %p\n", dwSessionHandle, pnProcInfoNeeded, pnProcInfo, rgAffectedApps, lpdwRebootReasons);

    if (!pnProcInfoNeeded || !pnProcInfo || !lpdwRebootReasons || (*pnProcInfo && !rgAffectedApps))
        return ERROR_BAD_ARGUMENTS;
    if (!(session = grab_session(dwSessionHandle))) return ERROR_INVALID_HANDLE;
    ret = get_affected_apps(session, &apps, &count);
    release_session();
    if (ret) return ret;

    *lpdwRebootReasons = RmRebootReasonNone;
    *pnProcInfoNeeded = count;
    if (*pnProcInfo < count)
        ret = ERROR_MORE_DATA;
    else
    {
        *pnProcInfo = count;
        for (i = 0; i < count; i++)
        {
            rgAffectedApps[i] = apps[i].info;
            if (apps[i].info.Process.dwProcessId == GetCurrentProcessId())
                *lpdwRebootReasons |= RmRebootReasonDetectedSelf;
        }
    }
    free(apps);
    return ret;
}

/***********************************************************************
 * RmRegisterResources (rstrtmgr.@)
 *
 * Register resources for a Restart Manager session
 */
DWORD WINAPI RmRegisterResources(DWORD dwSessionHandle, UINT nFiles, LPCWSTR rgsFilenames[],
                                                     UINT nApplications, RM_UNIQUE_PROCESS rgApplications[],
                                                     UINT nServices, LPCWSTR rgsServiceNames[])
{
    DWORD ret = ERROR_OUTOFMEMORY;
    struct session *session;
    void *ptr;
    UINT i;

    TRACE("%lu, %u, %p, %u, %p, %u, %p\n", dwSessionHandle, nFiles, rgsFilenames,
              nApplications, rgApplications, nServices, rgsServiceNames);

    if ((nFiles && !rgsFilenames) || (nApplications && !rgApplications) || (nServices && !rgsServiceNames))
        return ERROR_BAD_ARGUMENTS;
    if (!(session = grab_session(dwSessionHandle))) return ERROR_INVALID_HANDLE;

    if (nFiles)
    {
        if (!(ptr = realloc(session->files, (session->file_count + nFiles) * sizeof(*session->files)))) goto done;
        session->files = ptr;
        for (i = 0; i < nFiles; i++)
        {
            TRACE("file %s\n", debugstr_w(rgsFilenames[i]));
            if (!(session->files[session->file_count] = get_full_path(rgsFilenames[i]))) break;
            session->file_count++;
        }
        qsort(session->files, session->file_count, sizeof(*session->files), compare_paths);
        if (i < nFiles) goto done;
    }
    if (nApplications)
    {
        if (!(ptr = realloc(session->processes, (session->process_count + nApplications) * sizeof(*session->processes))))
            goto done;
        session->processes = ptr;
        memcpy(session->processes + session->process_count, rgApplications, nApplications * sizeof(*rgApplications));
        session->process_count += nApplications;
    }
    if (nServices)
    {
        if (!(ptr = realloc(session->services, (session->service_count + nServices) * sizeof(*session->services))))
            goto done;
        session->services = ptr;
        for (i = 0; i < nServices; i++)
        {
            if (!(session->services[session->service_count] = wcsdup(rgsServiceNames[i]))) goto done;
            session->service_count++;
        }
    }
    ret = ERROR_SUCCESS;

done:
    release_session();
    return ret;
}

/***********************************************************************
 * RmStartSession (rstrtmgr.@)
 *
 * Start a new Restart Manager session
 */
DWORD WINAPI RmStartSession(DWORD *sessionhandle, DWORD flags, WCHAR sessionkey[])
{
    const BYTE *bytes;
    UINT i, j;
    GUID guid;

    TRACE("%p, %ld, %p\n", sessionhandle, flags, sessionkey);

    if (!sessionhandle || !sessionkey) return ERROR_BAD_ARGUMENTS;

    EnterCriticalSection(&session_cs);
    for (i = 0; i < MAX_SESSIONS; i++) if (!sessions[i].used) break;
    if (i < MAX_SESSIONS) sessions[i].used = TRUE;
    LeaveCriticalSection(&session_cs);
    if (i == MAX_SESSIONS) return ERROR_MAX_SESSIONS_REACHED;

    CoCreateGuid(&guid);
    bytes = (const BYTE *)&guid;
    for (j = 0; j < RM_SESSION_KEY_LEN; j++) swprintf(sessionkey + j * 2, 3, L"%02x", bytes[j]);
    *sessionhandle = i;
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmRestart (rstrtmgr.@)
 */
DWORD WINAPI RmRestart(DWORD handle, DWORD flags, RM_WRITE_STATUS_CALLBACK status)
{
    SC_HANDLE manager, service;
    struct session *session;
    DWORD ret = ERROR_SUCCESS;
    UINT i;

    TRACE("%lu, 0x%08lx, %p\n", handle, flags, status);

    if (flags) return ERROR_BAD_ARGUMENTS;
    if (!(session = grab_session(handle))) return ERROR_INVALID_HANDLE;

    /* shortcut: only services are started again, applications need RegisterApplicationRestart() to be implemented. */
    for (i = 0; i < session->stopped_count; i++)
    {
        const struct app *app = &session->stopped[i];

        if (app->info.ApplicationType != RmService || app->no_restart) continue;
        if (!(manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT)))
        {
            ret = ERROR_FAIL_RESTART;
            break;
        }
        service = OpenServiceW(manager, app->info.strServiceShortName, SERVICE_START);
        if (!service || (!StartServiceW(service, 0, NULL) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING))
            ret = ERROR_FAIL_RESTART;
        if (service) CloseServiceHandle(service);
        CloseServiceHandle(manager);
    }
    free(session->stopped);
    session->stopped = NULL;
    session->stopped_count = 0;
    release_session();
    if (status) status(100);
    return ret;
}

/***********************************************************************
 * RmEndSession (rstrtmgr.@)
 */
DWORD WINAPI RmEndSession(DWORD handle)
{
    struct session *session;
    UINT i;

    TRACE("%lu\n", handle);

    if (!(session = grab_session(handle))) return ERROR_INVALID_HANDLE;
    free_strings(session->files, session->file_count);
    free_strings(session->services, session->service_count);
    for (i = 0; i < session->filter_count; i++)
    {
        free(session->filters[i].file);
        free(session->filters[i].service);
    }
    free(session->filters);
    free(session->processes);
    free(session->stopped);
    memset(session, 0, sizeof(*session));
    release_session();
    return ERROR_SUCCESS;
}

static BOOL stop_service(const WCHAR *name)
{
    SC_HANDLE manager, service;
    SERVICE_STATUS status;
    BOOL ret = FALSE;

    if (!(manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT))) return FALSE;
    if ((service = OpenServiceW(manager, name, SERVICE_STOP)))
    {
        ret = ControlService(service, SERVICE_CONTROL_STOP, &status);
        CloseServiceHandle(service);
    }
    CloseServiceHandle(manager);
    return ret;
}

/* Asks the application to close, returns FALSE if it refuses to. */
static BOOL close_windows(DWORD pid)
{
    struct window_list list;
    DWORD_PTR result;
    BOOL ret = TRUE;
    UINT i;

    get_process_windows(pid, &list);
    if (!list.count) ret = FALSE;
    for (i = 0; i < list.count && ret; i++)
    {
        /* it's fine if the window is gone by now */
        if (!SendMessageTimeoutW(list.windows[i], WM_QUERYENDSESSION, 0, ENDSESSION_CLOSEAPP, SMTO_ABORTIFHUNG,
                                 SHUTDOWN_TIMEOUT, &result))
            ret = !IsWindow(list.windows[i]);
        else
            ret = result;
    }
    TRACE("pid %lu, %u windows, accepted %d\n", pid, list.count, ret);
    for (i = 0; i < list.count; i++)
        SendMessageTimeoutW(list.windows[i], WM_ENDSESSION, ret, ENDSESSION_CLOSEAPP, SMTO_ABORTIFHUNG,
                            SHUTDOWN_TIMEOUT, &result);
    if (ret) for (i = 0; i < list.count; i++) PostMessageW(list.windows[i], WM_CLOSE, 0, 0);
    free(list.windows);
    return ret;
}

static BOOL shutdown_app(const struct app *app, BOOL force)
{
    const RM_PROCESS_INFO *info = &app->info;
    HANDLE process;
    BOOL ret;

    if (!(process = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, info->Process.dwProcessId)))
        return GetLastError() == ERROR_INVALID_PARAMETER;  /* already gone */

    ret = info->ApplicationType == RmService ? stop_service(info->strServiceShortName)
                                             : close_windows(info->Process.dwProcessId);
    if (ret) ret = !WaitForSingleObject(process, SHUTDOWN_TIMEOUT);
    if (!ret && force)
    {
        WARN("terminating %s, pid %lu\n", debugstr_w(app->path), info->Process.dwProcessId);
        ret = TerminateProcess(process, 0) && !WaitForSingleObject(process, SHUTDOWN_TIMEOUT);
    }
    CloseHandle(process);
    return ret;
}

/***********************************************************************
 * RmShutdown (rstrtmgr.@)
 */
DWORD WINAPI RmShutdown(DWORD handle, ULONG flags, RM_WRITE_STATUS_CALLBACK status)
{
    struct session *session;
    struct app *apps, *ptr;
    UINT i, count;
    DWORD ret;

    TRACE("%lu, 0x%08lx, %p\n", handle, flags, status);

    if (!(session = grab_session(handle))) return ERROR_INVALID_HANDLE;
    if ((ret = get_affected_apps(session, &apps, &count))) goto done;

    if (flags & RmShutdownOnlyRegistered)
    {
        /* No application can be registered for a restart yet. */
        for (i = 0; i < count; i++) if (!apps[i].no_shutdown && !apps[i].info.bRestartable) ret = ERROR_FAIL_SHUTDOWN;
    }

    for (i = 0; i < count && !ret; i++)
    {
        if (!apps[i].no_shutdown && apps[i].info.Process.dwProcessId != GetCurrentProcessId())
        {
            if (!shutdown_app(&apps[i], flags & RmForceShutdown)) ret = ERROR_FAIL_SHUTDOWN;
            else if ((ptr = realloc(session->stopped, (session->stopped_count + 1) * sizeof(*ptr))))
            {
                session->stopped = ptr;
                session->stopped[session->stopped_count++] = apps[i];
            }
        }
        if (status) status((i + 1) * 100 / count);
    }
    free(apps);
done:
    release_session();
    return ret;
}

static BOOL match_filter(const struct filter *filter, const WCHAR *file, const RM_UNIQUE_PROCESS *process,
                         const WCHAR *service)
{
    if (file) return filter->file && !wcsicmp(filter->file, file);
    if (service) return filter->service && !wcsicmp(filter->service, service);
    return !filter->file && !filter->service && same_process(&filter->process, process);
}

/***********************************************************************
 * RmAddFilter (rstrtmgr.@)
 */
DWORD WINAPI RmAddFilter(DWORD handle, LPCWSTR moduleName, RM_UNIQUE_PROCESS *process,
                         LPCWSTR serviceShortName, RM_FILTER_ACTION filter)
{
    struct filter new_filter = {0}, *ptr;
    struct session *session;

    TRACE("%lu, %s %p %s 0x%08x\n", handle, debugstr_w(moduleName), process,
        debugstr_w(serviceShortName), filter);

    if (!!moduleName + !!process + !!serviceShortName != 1) return ERROR_BAD_ARGUMENTS;
    if (filter != RmNoRestart && filter != RmNoShutdown) return ERROR_BAD_ARGUMENTS;
    if (!(session = grab_session(handle))) return ERROR_INVALID_HANDLE;

    new_filter.action = filter;
    if (moduleName) new_filter.file = get_full_path(moduleName);
    else if (serviceShortName) new_filter.service = wcsdup(serviceShortName);
    else new_filter.process = *process;

    if ((moduleName && !new_filter.file) || (serviceShortName && !new_filter.service) ||
        !(ptr = realloc(session->filters, (session->filter_count + 1) * sizeof(*ptr))))
    {
        release_session();
        free(new_filter.file);
        free(new_filter.service);
        return ERROR_OUTOFMEMORY;
    }
    session->filters = ptr;
    session->filters[session->filter_count++] = new_filter;
    release_session();
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmRemoveFilter (rstrtmgr.@)
 */
DWORD WINAPI RmRemoveFilter(DWORD handle, LPCWSTR moduleName, RM_UNIQUE_PROCESS *process,
                            LPCWSTR serviceShortName)
{
    DWORD ret = ERROR_NOT_FOUND;
    struct session *session;
    WCHAR *path = NULL;
    UINT i = 0;

    TRACE("%lu, %s %p %s\n", handle, debugstr_w(moduleName), process,
        debugstr_w(serviceShortName));

    if (!!moduleName + !!process + !!serviceShortName != 1) return ERROR_BAD_ARGUMENTS;
    if (moduleName && !(path = get_full_path(moduleName))) return ERROR_OUTOFMEMORY;
    if (!(session = grab_session(handle)))
    {
        free(path);
        return ERROR_INVALID_HANDLE;
    }
    while (i < session->filter_count)
    {
        struct filter *filter = &session->filters[i];

        if (!match_filter(filter, path, process, serviceShortName))
        {
            i++;
            continue;
        }
        free(filter->file);
        free(filter->service);
        *filter = session->filters[--session->filter_count];
        ret = ERROR_SUCCESS;
    }
    release_session();
    free(path);
    return ret;
}
