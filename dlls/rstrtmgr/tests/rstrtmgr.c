/*
 * Restart Manager tests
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

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "restartmanager.h"

#include "wine/test.h"

static WCHAR child_path[MAX_PATH];

/* The child refuses to close when it's called with "refuse". */
static BOOL refuse;

static LRESULT WINAPI child_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    switch (msg)
    {
    case WM_QUERYENDSESSION:
        if (!(lparam & ENDSESSION_CLOSEAPP)) ExitProcess(10);
        return !refuse;
    case WM_ENDSESSION:
        if (wparam) ExitProcess(42);
        return 0;
    case WM_CLOSE:
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static void child_process(const char *mode)
{
    WNDCLASSW wc = {0};
    HANDLE event;
    MSG msg;

    refuse = !strcmp(mode, "refuse");
    wc.lpfnWndProc = child_wnd_proc;
    wc.lpszClassName = L"rstrtmgr_test";
    RegisterClassW(&wc);
    CreateWindowW(L"rstrtmgr_test", L"child", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 100, 100, 0, 0, 0, 0);
    event = OpenEventA(EVENT_MODIFY_STATE, FALSE, "rstrtmgr_test_ready");
    SetEvent(event);
    while (GetMessageW(&msg, 0, 0, 0)) DispatchMessageW(&msg);
}

static void start_child(const char *mode, PROCESS_INFORMATION *pi)
{
    STARTUPINFOW si = { sizeof(si) };
    WCHAR cmdline[MAX_PATH + 50];
    HANDLE event;
    BOOL ret;

    event = CreateEventA(NULL, FALSE, FALSE, "rstrtmgr_test_ready");
    swprintf(cmdline, ARRAY_SIZE(cmdline), L"\"%s\" rstrtmgr %S", child_path, mode);
    ret = CreateProcessW(child_path, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, pi);
    ok(ret, "CreateProcess failed, error %lu\n", GetLastError());
    ok(!WaitForSingleObject(event, 10000), "child is not ready\n");
    CloseHandle(event);
}

static void stop_child(PROCESS_INFORMATION *pi)
{
    TerminateProcess(pi->hProcess, 0);
    WaitForSingleObject(pi->hProcess, 5000);
    CloseHandle(pi->hThread);
    CloseHandle(pi->hProcess);
}

static DWORD start_session(const WCHAR *file)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD session, ret;

    ret = RmStartSession(&session, 0, key);
    ok(!ret, "RmStartSession returned %lu\n", ret);
    ret = RmRegisterResources(session, 1, &file, 0, NULL, 0, NULL);
    ok(!ret, "RmRegisterResources returned %lu\n", ret);
    return session;
}

static void test_session(void)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1], key2[CCH_RM_SESSION_KEY + 1];
    DWORD session = 0xdeadbeef, session2 = 0xdeadbeef, ret, reason;
    UINT needed, count = 0;

    memset(key, 0, sizeof(key));
    ret = RmStartSession(&session, 0, key);
    ok(!ret, "got %lu\n", ret);
    ok(wcslen(key) == CCH_RM_SESSION_KEY, "got key %s\n", debugstr_w(key));
    ret = RmStartSession(&session2, 0, key2);
    ok(!ret, "got %lu\n", ret);
    ok(session != session2, "got the same session %lu\n", session);
    ok(wcscmp(key, key2), "got the same key %s\n", debugstr_w(key));

    needed = 0xdeadbeef;
    ret = RmGetList(session, &needed, &count, NULL, &reason);
    ok(!ret, "got %lu\n", ret);
    ok(!needed, "got %u\n", needed);
    ok(!count, "got %u\n", count);
    ok(reason == RmRebootReasonNone, "got %#lx\n", reason);

    ret = RmEndSession(session2);
    ok(!ret, "got %lu\n", ret);
    ret = RmEndSession(session2);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);
    ret = RmGetList(session2, &needed, &count, NULL, &reason);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);
    ret = RmRegisterResources(session2, 0, NULL, 0, NULL, 0, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);
    ret = RmShutdown(session2, 0, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);
    ret = RmEndSession(session);
    ok(!ret, "got %lu\n", ret);
}

static void test_list(void)
{
    const WCHAR *unused = L"C:\\rstrtmgr_unused_file";
    FILETIME creation, exit, kernel, user;
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD session, ret, reason;
    RM_PROCESS_INFO info[2];
    RM_UNIQUE_PROCESS process;
    PROCESS_INFORMATION pi;
    UINT needed, count;

    start_child("accept", &pi);

    session = start_session(unused);
    count = ARRAY_SIZE(info);
    ret = RmGetList(session, &needed, &count, info, &reason);
    ok(!ret, "got %lu\n", ret);
    ok(!count, "got %u\n", count);
    RmEndSession(session);

    session = start_session(child_path);
    count = 0;
    needed = 0;
    ret = RmGetList(session, &needed, &count, NULL, &reason);
    ok(ret == ERROR_MORE_DATA, "got %lu\n", ret);
    ok(needed == 1, "got %u\n", needed);

    count = ARRAY_SIZE(info);
    memset(info, 0xcc, sizeof(info));
    ret = RmGetList(session, &needed, &count, info, &reason);
    ok(!ret, "got %lu\n", ret);
    ok(count == 1, "got %u\n", count);
    ok(reason == RmRebootReasonNone, "got %#lx\n", reason);
    if (count == 1)
    {
        GetProcessTimes(pi.hProcess, &creation, &exit, &kernel, &user);
        ok(info[0].Process.dwProcessId == pi.dwProcessId, "got pid %lu, expected %lu\n",
           info[0].Process.dwProcessId, pi.dwProcessId);
        ok(!memcmp(&info[0].Process.ProcessStartTime, &creation, sizeof(creation)), "got wrong start time\n");
        ok(info[0].ApplicationType == RmMainWindow, "got type %u\n", info[0].ApplicationType);
        ok(info[0].AppStatus == RmStatusRunning, "got status %#lx\n", info[0].AppStatus);
        ok(info[0].strAppName[0], "got no name\n");
        ok(!info[0].strServiceShortName[0], "got service %s\n", debugstr_w(info[0].strServiceShortName));
    }

    /* filtered applications are listed, but they are not closed */
    ret = RmAddFilter(session, child_path, NULL, NULL, RmNoShutdown);
    ok(!ret, "got %lu\n", ret);
    ret = RmShutdown(session, RmForceShutdown, NULL);
    ok(!ret || ret == ERROR_FAIL_NOACTION_REBOOT, "got %lu\n", ret);
    ok(WaitForSingleObject(pi.hProcess, 500) == WAIT_TIMEOUT, "the filtered child was closed\n");
    RmEndSession(session);

    /* processes can be registered directly */
    ret = RmStartSession(&session, 0, key);
    ok(!ret, "got %lu\n", ret);
    process.dwProcessId = pi.dwProcessId;
    GetProcessTimes(pi.hProcess, &process.ProcessStartTime, &exit, &kernel, &user);
    ret = RmRegisterResources(session, 0, NULL, 1, &process, 0, NULL);
    ok(!ret, "got %lu\n", ret);
    count = ARRAY_SIZE(info);
    ret = RmGetList(session, &needed, &count, info, &reason);
    ok(!ret, "got %lu\n", ret);
    ok(count == 1, "got %u\n", count);
    RmEndSession(session);

    stop_child(&pi);
}

static UINT last_progress;

static void CDECL status_callback(UINT percent)
{
    ok(percent <= 100, "got %u\n", percent);
    last_progress = percent;
}

static void test_shutdown(void)
{
    PROCESS_INFORMATION pi;
    DWORD session, ret, code;

    start_child("accept", &pi);
    session = start_session(child_path);
    ret = RmShutdown(session, 0, status_callback);
    ok(!ret, "got %lu\n", ret);
    ok(last_progress == 100, "got %u\n", last_progress);
    ok(!WaitForSingleObject(pi.hProcess, 0), "the child is still running\n");
    GetExitCodeProcess(pi.hProcess, &code);
    ok(code == 42, "got exit code %lu\n", code);
    ret = RmRestart(session, 0, NULL);
    ok(!ret, "got %lu\n", ret);
    RmEndSession(session);
    stop_child(&pi);

    start_child("refuse", &pi);
    session = start_session(child_path);
    ret = RmShutdown(session, 0, NULL);
    ok(ret == ERROR_FAIL_SHUTDOWN, "got %lu\n", ret);
    ok(WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT, "the child was closed\n");
    ret = RmShutdown(session, RmForceShutdown, NULL);
    ok(!ret, "got %lu\n", ret);
    ok(!WaitForSingleObject(pi.hProcess, 0), "the child is still running\n");
    RmEndSession(session);
    stop_child(&pi);
}

START_TEST(rstrtmgr)
{
    WCHAR path[MAX_PATH], dir[MAX_PATH];
    char **argv;
    int argc;

    argc = winetest_get_mainargs(&argv);
    if (argc >= 3)
    {
        child_process(argv[2]);
        return;
    }

    /* use a copy, so that only the child runs from it */
    GetModuleFileNameW(NULL, path, ARRAY_SIZE(path));
    GetTempPathW(ARRAY_SIZE(dir), dir);
    GetLongPathNameW(dir, dir, ARRAY_SIZE(dir));
    swprintf(child_path, ARRAY_SIZE(child_path), L"%srstrtmgr_child.exe", dir);
    if (!CopyFileW(path, child_path, FALSE))
    {
        skip("could not copy the test, error %lu\n", GetLastError());
        return;
    }

    test_session();
    test_list();
    test_shutdown();

    DeleteFileW(child_path);
}
