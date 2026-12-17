// 在同一翻译单元控制上游模型，确保游戏快捷键和推理读取同一份状态。
#include "LmxxfNrRuntime.cpp"
extern "C" __declspec(dllexport) void SelectModel(unsigned mode) {
  // 避免上游再次响应 F9 或从配置覆盖当前选择。
  _putenv_s("DLSS5_HOT_RELOAD", "0");
  _putenv_s("DLSS5_MULTI_PASS_HOTKEY", "0");
  dlss5_mode::Request(mode);
}
