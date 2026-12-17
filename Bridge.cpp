#define WIN32_LEAN_AND_MEAN
#include <cstddef>
#include <cstdint>
#include <windows.h>

void ProcessFrame(void *commandList, void *color, unsigned width,
                  unsigned height, unsigned state);

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {
// AMD FidelityFX SDK 2.4.0，ffx_api.h / ffx_api_types.h / ffx_upscale.h。
// 仅映射 x64 调用需要的前缀，构建代理无需安装 SDK。
constexpr uint64_t DispatchUpscale = 0x00010001;
struct Header {
  uint64_t type;
  Header *next;
};

struct Resource {
  void *resource;
  uint32_t description[8];
  uint32_t state;
};

struct Upscale {
  Header header;
  void *commandList;
  Resource color, depth, motionVectors, exposure, reactive,
      transparencyAndComposition, output;
  float jitterOffset[2], motionVectorScale[2];
  uint32_t width, height;
};
static_assert(offsetof(Upscale, color) == 24 &&
              offsetof(Upscale, exposure) == 168);
static_assert(offsetof(Upscale, width) == 376);

constexpr uint32_t RuntimeError = 3; // FFX_API_RETURN_ERROR_RUNTIME_ERROR

HMODULE LoadOriginal() {
  wchar_t path[MAX_PATH];
  DWORD size = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH);
  if (!size || size == MAX_PATH)
    return nullptr;
  // 原库与代理同目录，不能依赖进程当前工作目录。
  wchar_t *file = wcsrchr(path, L'\\') + 1;
  wcscpy_s(file, MAX_PATH - (file - path), L"OriginalFfx.dll");
  return LoadLibraryW(path);
}

FARPROC Resolve(const char *name) {
  // 首次调用再加载，避免在 DllMain 中递归加载依赖。
  static HMODULE original = LoadOriginal();
  return original ? GetProcAddress(original, name) : nullptr;
}
} // namespace

extern "C" uint32_t ffxConfigure(void **context, const Header *desc) {
  static auto fn = reinterpret_cast<decltype(&ffxConfigure)>(Resolve("ffxConfigure"));
  return fn ? fn(context, desc) : RuntimeError;
}

extern "C" uint32_t ffxCreateContext(void **context, Header *desc, const void *callbacks) {
  static auto fn = reinterpret_cast<decltype(&ffxCreateContext)>(Resolve("ffxCreateContext"));
  return fn ? fn(context, desc, callbacks) : RuntimeError;
}

extern "C" uint32_t ffxDestroyContext(void **context, const void *callbacks) {
  static auto fn = reinterpret_cast<decltype(&ffxDestroyContext)>(Resolve("ffxDestroyContext"));
  return fn ? fn(context, callbacks) : RuntimeError;
}

extern "C" uint32_t ffxQuery(void **context, Header *desc) {
  static auto fn = reinterpret_cast<decltype(&ffxQuery)>(Resolve("ffxQuery"));
  return fn ? fn(context, desc) : RuntimeError;
}

extern "C" uint32_t ffxDispatch(void **context, const Header *desc) {
  static auto dispatch = reinterpret_cast<decltype(&ffxDispatch)>(Resolve("ffxDispatch"));
  if (!dispatch)
    return RuntimeError;

  if (desc && desc->type == DispatchUpscale) {
    const auto &frame = *reinterpret_cast<const Upscale *>(desc);
    // 在 FSR 读取输入前录制，ProcessFrame 返回时须恢复资源的声明状态。
    ProcessFrame(frame.commandList, frame.color.resource, frame.width,
                 frame.height, frame.color.state);
  }
  return dispatch(context, desc);
}
