/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The game-side RumbleBackend: XInput for the main motors, Windows.Gaming.Input for the trigger motors.
// Upstream: shaneomac1337/NFS-XtendedInput @ b5aa64ca241c43ad2fbab316896f2ccf43efea96, src/NFS_XtendedInput_Rumble.h
// (RumbleGetTime, namespace RumbleWGI, the XInput calls of IFeedback::Send and RumbleStopAllPads).
//
// Only the ASI includes this; link xinput (XInput9_1_0.lib or xinput.lib). Windows.Gaming.Input is loaded from
// combase.dll at runtime, so the ASI still starts where it is missing.

#pragma once

#include <windows.h>
#include <Xinput.h>
#include <roapi.h>
#include <windows.gaming.input.h>

#include "RumbleCore.h"

// seconds on the performance counter
inline double RumbleGetTime() {
  static LARGE_INTEGER freq = {0};
  if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return (double)now.QuadPart / (double)freq.QuadPart;
}

class RumbleWinBackend : public RumbleBackend {
 public:
  RumbleWinBackend() : mTried(false), mStatics(NULL), mRawStatics(NULL), mPadCount(0), mSteamPad(false), mPadListTime(-1.0) {}

  bool SetMotors(int pad, int left, int right) override {
    XINPUT_VIBRATION vib = {(WORD)left, (WORD)right};
    return XInputSetState((DWORD)pad, &vib) == ERROR_SUCCESS;
  }

  // starts Windows.Gaming.Input on first use and re-checks the pads once a second
  bool QueryTriggerPads(double now, int& count, bool& steamPad) override {
    if (!Init()) return false;
    if (mPadListTime < 0.0 || now - mPadListTime > 1.0) {
      mPadListTime = now;
      RefreshPads();
    }
    count    = mPadCount;
    steamPad = mSteamPad;
    return true;
  }

  void SetTriggerPads(double leftMotor, double rightMotor, double leftTrigger, double rightTrigger) override {
    if (!mStatics) return;  // never started
    ABI::Windows::Gaming::Input::GamepadVibration vib = {leftMotor, rightMotor, leftTrigger, rightTrigger};
    for (int i = 0; i < mPadCount; i++) mPads[i]->put_Vibration(vib);
  }

 private:
  typedef HRESULT(WINAPI* RoInitialize_t)(RO_INIT_TYPE);
  typedef HRESULT(WINAPI* RoGetActivationFactory_t)(HSTRING, REFIID, void**);
  typedef HRESULT(WINAPI* WindowsCreateStringReference_t)(PCWSTR, UINT32, HSTRING_HEADER*, HSTRING*);
  typedef ABI::Windows::Gaming::Input::IGamepad                                                 IGamepad;
  typedef ABI::Windows::Foundation::Collections::IVectorView<ABI::Windows::Gaming::Input::Gamepad*> GamepadList;

  static const UINT16 STEAM_VIRTUAL_VID = 0x28DE;  // Valve
  static const int    MAX_PADS          = 8;

  static HRESULT GetFactory(WindowsCreateStringReference_t createStringRef, RoGetActivationFactory_t roGetFactory, const wchar_t* className,
                            UINT32 length, REFIID iid, void** factory) {
    HSTRING_HEADER header;
    HSTRING        name;
    HRESULT        hr = createStringRef(className, length, &header, &name);
    if (FAILED(hr)) return hr;
    return roGetFactory(name, iid, factory);
  }

  bool Init() {
    if (mTried) return mStatics != NULL;
    mTried          = true;
    HMODULE combase = LoadLibraryExA("combase.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!combase) return false;
    RoInitialize_t                 roInitialize    = (RoInitialize_t)GetProcAddress(combase, "RoInitialize");
    RoGetActivationFactory_t       roGetFactory    = (RoGetActivationFactory_t)GetProcAddress(combase, "RoGetActivationFactory");
    WindowsCreateStringReference_t createStringRef = (WindowsCreateStringReference_t)GetProcAddress(combase, "WindowsCreateStringReference");
    if (!roInitialize || !roGetFactory || !createStringRef) return false;

    // like SDL: prefer a single-threaded apartment (what the game's own COM users expect); if the thread is already in
    // the multithreaded one that fails with RPC_E_CHANGED_MODE and the existing apartment is used
    if (roInitialize(RO_INIT_SINGLETHREADED) == RPC_E_CHANGED_MODE) roInitialize(RO_INIT_MULTITHREADED);
    static const wchar_t gamepadClass[] = L"Windows.Gaming.Input.Gamepad";
    static const wchar_t rawClass[]     = L"Windows.Gaming.Input.RawGameController";
    if (FAILED(GetFactory(createStringRef, roGetFactory, gamepadClass, _countof(gamepadClass) - 1,
                          __uuidof(ABI::Windows::Gaming::Input::IGamepadStatics), (void**)&mStatics)))
      mStatics = NULL;
    if (FAILED(GetFactory(createStringRef, roGetFactory, rawClass, _countof(rawClass) - 1,
                          __uuidof(ABI::Windows::Gaming::Input::IRawGameControllerStatics), (void**)&mRawStatics)))
      mRawStatics = NULL;
    return mStatics != NULL;
  }

  // Steam Input's virtual controller carries Valve's vendor id on the raw controller (SDL checks the same)
  bool IsSteamVirtualPad(IGamepad* pad) {
    if (!mRawStatics) return false;
    bool                                          steam = false;
    ABI::Windows::Gaming::Input::IGameController* ctrl  = NULL;
    if (SUCCEEDED(pad->QueryInterface(__uuidof(ABI::Windows::Gaming::Input::IGameController), (void**)&ctrl)) && ctrl) {
      ABI::Windows::Gaming::Input::IRawGameController* raw = NULL;
      if (SUCCEEDED(mRawStatics->FromGameController(ctrl, &raw)) && raw) {
        UINT16 vid = 0;
        if (SUCCEEDED(raw->get_HardwareVendorId(&vid))) steam = vid == STEAM_VIRTUAL_VID;
        raw->Release();
      }
      ctrl->Release();
    }
    return steam;
  }

  void RefreshPads() {
    for (int i = 0; i < mPadCount; i++) mPads[i]->Release();
    mPadCount         = 0;
    mSteamPad         = false;
    GamepadList* list = NULL;
    if (FAILED(mStatics->get_Gamepads(&list)) || !list) return;
    unsigned int count = 0;
    list->get_Size(&count);
    for (unsigned int i = 0; i < count && mPadCount < MAX_PADS; i++) {
      IGamepad* pad = NULL;
      if (SUCCEEDED(list->GetAt(i, &pad)) && pad) {
        if (IsSteamVirtualPad(pad)) mSteamPad = true;
        mPads[mPadCount++] = pad;
      }
    }
    list->Release();
  }

  bool                                                    mTried;
  ABI::Windows::Gaming::Input::IGamepadStatics*           mStatics;
  ABI::Windows::Gaming::Input::IRawGameControllerStatics* mRawStatics;  // Windows 10 1607+, only used to spot Steam's virtual pad
  IGamepad*                                               mPads[MAX_PADS];  // cached, the list is refreshed once a second
  int                                                     mPadCount;
  bool                                                    mSteamPad;  // one of the cached pads is Steam Input's virtual controller
  double                                                  mPadListTime;
};
