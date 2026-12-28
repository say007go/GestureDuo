#pragma once
#include <shlobj.h>
#include <exdisp.h>
#include <shlguid.h>

namespace shellview {
template<class T> struct Ref {
  T* ptr=nullptr;
  ~Ref(){if(ptr)ptr->Release();}
};
inline HRESULT refresh(){
  Ref<IShellWindows> windows;
  HRESULT hr=CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&windows.ptr));
  if(FAILED(hr))return hr;
  VARIANT place{},root{};
  place.vt=VT_I4;place.lVal=CSIDL_DESKTOP;
  long hwnd=0;
  Ref<IDispatch> dispatch;
  hr=windows.ptr->FindWindowSW(&place,&root,SWC_DESKTOP,&hwnd,SWFO_NEEDDISPATCH,&dispatch.ptr);
  if(FAILED(hr)||!dispatch.ptr)return FAILED(hr)?hr:E_FAIL;
  Ref<IServiceProvider> services;
  hr=dispatch.ptr->QueryInterface(IID_PPV_ARGS(&services.ptr));
  if(FAILED(hr))return hr;
  Ref<IShellBrowser> shell;
  hr=services.ptr->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&shell.ptr));
  if(FAILED(hr))return hr;
  Ref<IShellView> view;
  hr=shell.ptr->QueryActiveShellView(&view.ptr);
  if(FAILED(hr)||!view.ptr)return FAILED(hr)?hr:E_FAIL;
  return view.ptr->Refresh();
}
struct Apartment{
 HRESULT status=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 ~Apartment(){if(SUCCEEDED(status))CoUninitialize();}
};
}
