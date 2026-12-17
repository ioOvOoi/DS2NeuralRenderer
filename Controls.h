#pragma once
#include <algorithm>
struct Controls {
  static constexpr auto path = L".\\NeuralRenderer.ini";
  static int read(const wchar_t *key, int initial, int maximum) {
    auto n = GetPrivateProfileIntW(L"Look", key, initial, path);
    return n <= unsigned(maximum) ? int(n) : initial;
  }
  int model = read(L"Model", 1, 3), detail = read(L"Detail", 150, 150),
      color = read(L"Color", 0, 100);
  bool disabled = false, changed = true;
  unsigned previous = 0;
  void poll() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid != GetCurrentProcessId()) {
      previous = 0;
      return;
    }
    unsigned keys = 0;
    for (int i = 0; i < 5; i++)
      if (GetAsyncKeyState(VK_F6 + i) & 0x8000)
        keys |= 1u << i;
    unsigned edge = keys & ~previous;
    previous = keys;
    if (!edge)
      return;
    if (edge & 1) {
      disabled = !disabled;
      logLine("F6 enabled=%d", !disabled);
    }
    if (!(edge & 30))
      return;
    if (edge & 8)
      model = (model + 1) % 4;
    int &value = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? color : detail;
    if (edge & 2)
      value = value >= 5 ? value - 5 : 0;
    if (edge & 4)
      value = (std::min)(value + 5, &value == &color ? 100 : 150);
    if (edge & 16) {
      model = 1;
      detail = 150;
      color = 0;
      disabled = false;
    }
    wchar_t settings[96];
    swprintf_s(settings, L"Model=%d%cDetail=%d%cColor=%d%c", model, 0, detail,
               0, color, 0);
    if (!WritePrivateProfileSectionW(L"Look", settings, path))
      logLine("settings write failed %u", GetLastError());
    changed = true;
  }
};
Controls controls;
