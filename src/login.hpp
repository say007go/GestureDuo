#pragma once
#include "shellview.hpp"

// The per-user shortcut is the source of truth. Merely opening Settings never
// creates an entry, and moving a portable copy does not silently redirect one.
namespace login {
constexpr wchar_t flag[] = L"--background";
constexpr wchar_t tag[] = L"GestureDuo · 后台启动";
enum State { Off, On, OtherCopy, Unavailable };
State current = Off;
wstring path, exe;
void initialize(bool isolated) {
  wchar_t module[32768];
  DWORD n = GetModuleFileNameW(nullptr, module, 32768);
  if (!n || n >= 32768)
    return;
  exe.assign(module, n);
  if (isolated) {
    path = exe.substr(0, exe.find_last_of(L'\\') + 1) + L"login-test-" +
           to_wstring(GetCurrentProcessId()) + L".lnk";
    return;
  }
  PWSTR folder = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, KF_FLAG_DEFAULT, nullptr,
                                     &folder))) {
    path = wstring(folder) + L"\\GestureDuo.lnk";
    CoTaskMemFree(folder);
  }
}
State inspect() {
  if (path.empty() || exe.empty())
    return Unavailable;
  DWORD attr = GetFileAttributesW(path.c_str());
  if (attr == INVALID_FILE_ATTRIBUTES)
    return GetLastError() == ERROR_FILE_NOT_FOUND ? Off : Unavailable;
  if (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
    return Unavailable;
  shellview::Ref<IShellLinkW> link;
  shellview::Ref<IPersistFile> file;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&link.ptr))) ||
      FAILED(link.ptr->QueryInterface(IID_PPV_ARGS(&file.ptr))) ||
      FAILED(file.ptr->Load(path.c_str(), STGM_READ)))
    return Unavailable;
  wchar_t args[512]{}, desc[512]{}, target[32768]{};
  if (FAILED(link.ptr->GetDescription(desc, 512)) || wcscmp(desc, tag) ||
      FAILED(link.ptr->GetArguments(args, 512)) || wcscmp(args, flag) ||
      FAILED(link.ptr->GetPath(target, 32768, nullptr, SLGP_RAWPATH)))
    return Unavailable;
  return _wcsicmp(target, exe.c_str()) ? OtherCopy : On;
}
bool enable(bool replace) {
  if (inspect() != (replace ? OtherCopy : Off))
    return false;
  shellview::Ref<IShellLinkW> link;
  shellview::Ref<IPersistFile> file;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&link.ptr))) ||
      FAILED(link.ptr->SetPath(exe.c_str())) ||
      FAILED(link.ptr->SetArguments(flag)) ||
      FAILED(link.ptr->SetWorkingDirectory(
          exe.substr(0, exe.find_last_of(L'\\')).c_str())) ||
      FAILED(link.ptr->SetDescription(tag)) ||
      FAILED(link.ptr->SetShowCmd(SW_SHOWNORMAL)) ||
      FAILED(link.ptr->QueryInterface(IID_PPV_ARGS(&file.ptr))))
    return false;
  auto tmp = path + L"." + to_wstring(GetCurrentProcessId()) + L".tmp.lnk";
  if (GetFileAttributesW(tmp.c_str()) != INVALID_FILE_ATTRIBUTES)
    return false;
  if (FAILED(file.ptr->Save(tmp.c_str(), TRUE)))
    return false;
  file.ptr->Release();
  file.ptr = nullptr;
  link.ptr->Release();
  link.ptr = nullptr;
  for (int attempt = 0; attempt < 5; attempt++) {
    if (MoveFileExW(tmp.c_str(), path.c_str(),
                    replace ? MOVEFILE_REPLACE_EXISTING : 0))
      return inspect() == On;
    auto error = GetLastError();
    if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED)
      break;
    Sleep(20 * (attempt + 1));
  }
  DeleteFileW(tmp.c_str());
  return false;
}
bool disable() {
  for (int attempt = 0; attempt < 5; attempt++) {
    if (inspect() != On)
      return false;
    if (DeleteFileW(path.c_str()))
      return inspect() == Off;
    auto error = GetLastError();
    if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED)
      break;
    Sleep(20 * (attempt + 1));
  }
  return false;
}
void toggle(HWND owner, bool testing) {
  current = inspect();
  if (current == OtherCopy && !testing &&
      MessageBoxW(owner,
                  L"另一份 GestureDuo 已设为开机启动。要改为启动当前这份吗？",
                  L"开机自启动", MB_OKCANCEL | MB_DEFBUTTON2) != IDOK)
    return;
  bool ok = current == On
                ? disable()
                : current != Unavailable && enable(current == OtherCopy);
  current = inspect();
  if (!ok && !testing)
    MessageBoxW(
        owner,
        L"无法更改开机自启动。请检查启动文件夹的权限或是否已有同名快捷方式。",
        L"GestureDuo", MB_ICONWARNING);
}
} // namespace login
