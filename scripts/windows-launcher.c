/* Portable Windows entry point. Unlike a .cmd file this is a GUI program,
 * so launching it from Explorer never opens a terminal window. */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <stdlib.h>
#include <stdio.h>

static wchar_t *
join(const wchar_t *a, const wchar_t *b)
{
   size_t n = wcslen(a) + wcslen(b) + 1;
   wchar_t *p = malloc(n * sizeof(*p));
   if (p) { wcscpy(p, a); wcscat(p, b); }
   return p;
}

static BOOL
set_path(const wchar_t *key, const wchar_t *root, const wchar_t *suffix)
{
   wchar_t *path = join(root, suffix);
   BOOL ok = path && SetEnvironmentVariableW(key, path);
   free(path);
   return ok;
}

int WINAPI
wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show)
{
   (void)instance; (void)previous; (void)show;
   wchar_t root[32768], sys[MAX_PATH], win[MAX_PATH];
   DWORD len = GetModuleFileNameW(NULL, root, ARRAYSIZE(root));
   wchar_t *slash, *exe = NULL, *command = NULL, *path = NULL;
   const wchar_t *const prefixes[] = {
      L"WAR2EDIT_PREFIX", L"ELM_PREFIX", L"ECORE_PREFIX",
      L"ECORE_EVAS_PREFIX", L"EVAS_PREFIX", L"EDJE_PREFIX",
      L"EFREET_PREFIX", L"EFL_PREFIX", L"ECORE_CON_PREFIX", L"EINA_PREFIX"
   };
   if (!len || len >= ARRAYSIZE(root) || !(slash = wcsrchr(root, L'\\')))
     goto fail;
   *slash = L'\0';
   exe = join(root, L"\\bin\\war2edit.exe");
   if (!exe) goto fail;
   if (!GetSystemDirectoryW(sys, ARRAYSIZE(sys)) ||
       !GetWindowsDirectoryW(win, ARRAYSIZE(win))) goto fail;
   size_t path_len = wcslen(root) + wcslen(sys) + wcslen(win) + 16;
   path = malloc(path_len * sizeof(*path));
   if (!path) goto fail;
   swprintf(path, path_len, L"%ls\\bin;%ls;%ls", root, sys, win);
   if (!SetEnvironmentVariableW(L"PATH", path)) goto fail;
   for (size_t i = 0; i < ARRAYSIZE(prefixes); ++i)
     if (!SetEnvironmentVariableW(prefixes[i], root)) goto fail;
   if (!set_path(L"WAR2EDIT_BIN_DIR", root, L"\\bin") ||
       !set_path(L"WAR2EDIT_DATA_DIR", root, L"\\share\\war2edit") ||
       !set_path(L"WAR2EDIT_LIB_DIR", root, L"\\lib") ||
       !set_path(L"ELM_DATA_DIR", root, L"\\share\\elementary") ||
       !set_path(L"ELM_LIB_DIR", root, L"\\lib") ||
       !set_path(L"EFREET_BIN_DIR", root, L"\\bin") ||
       !SetEnvironmentVariableW(L"ELM_ENGINE", L"software_gdi")) goto fail;

   size_t command_len = wcslen(exe) + wcslen(args) + 5;
   command = malloc(command_len * sizeof(*command));
   if (!command) goto fail;
   swprintf(command, command_len, L"\"%ls\" %ls", exe, args);
   STARTUPINFOW startup = {0};
   PROCESS_INFORMATION process = {0};
   startup.cb = sizeof(startup);
   /* The editor retains its console subsystem for redirected CI logs.
    * The portable GUI launcher runs it without allocating a console. */
   if (!CreateProcessW(exe, command, NULL, NULL, FALSE,
                       CREATE_NO_WINDOW, NULL, NULL, &startup, &process))
     goto fail;
   CloseHandle(process.hThread);
   CloseHandle(process.hProcess);
   free(command);
   free(path);
   free(exe);
   return 0;

fail:
   MessageBoxW(NULL,
       L"Could not start War2Edit. Extract the entire ZIP and keep the bin, lib and share folders next to War2Edit.exe.",
       L"War2Edit", MB_OK | MB_ICONERROR);
   free(command);
   free(path);
   free(exe);
   return 1;
}
