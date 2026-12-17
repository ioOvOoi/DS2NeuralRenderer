#include <LmxxfNrApi.h>
#include <MinHook.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <d3d12.h>
#include <filesystem>
#include <windows.h>
#include <wrl/client.h>

namespace {
using Microsoft::WRL::ComPtr;
using List = ID3D12GraphicsCommandList;
using Queue = ID3D12CommandQueue;
using Resource = ID3D12Resource;
using Execute = void(STDMETHODCALLTYPE *)(Queue *, UINT,
                                          ID3D12CommandList *const *);
Execute submit;
std::atomic<ID3D12CommandList *> watched;
std::atomic<Queue *> observed;

void logLine(const char *fmt, ...) {
  FILE *f = nullptr;
  if (fopen_s(&f, "NeuralRenderer.log", "a"))
    return;
  va_list args;
  va_start(args, fmt);
  vfprintf(f, fmt, args);
  va_end(args);
  fputc('\n', f);
  fclose(f);
}

// 只识别实际提交过超分命令列表的队列。首次提交原样放行。
#include "Inference.h"
Inference* network=nullptr;
void STDMETHODCALLTYPE onExecute(Queue *queue, UINT count,
                                 ID3D12CommandList *const *lists) {
  auto *target = watched.load();
  submit(queue, count, lists);
  if (!target)
    return;
  for (UINT i = 0; i < count; ++i) {
    if (lists[i] != target)
      continue;
    if (!observed.load())
      logLine("queue=%p batch=%u index=%u type=%u", queue, count, i,
              queue->GetDesc().Type);
    if(network) network->retire();
    if(count==1 && !observed.load()) {queue->AddRef();observed.store(queue);}
    watched.store(nullptr);
    break;
  }
}

bool observe(ID3D12Device *device, D3D12_COMMAND_LIST_TYPE type) {
  D3D12_COMMAND_QUEUE_DESC desc{};
  desc.Type = type;
  ComPtr<Queue> probe;
  if (FAILED(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&probe))))
    return false;
  auto *method = (*reinterpret_cast<void ***>(probe.Get()))[10];
  return MH_Initialize() == MH_OK &&
         MH_CreateHook(method, reinterpret_cast<void *>(onExecute),
                       reinterpret_cast<void **>(&submit)) == MH_OK &&
         MH_EnableHook(method) == MH_OK;
}
} // namespace

void ProcessFrame(void *commands, void *input, unsigned width, unsigned height,
                  unsigned state) {
  auto *list = static_cast<List *>(commands);
  auto *color = static_cast<Resource *>(input);
  if (!list || !color)
    return;
  static unsigned long long frames = 0;
  ++frames;
  ComPtr<ID3D12Device> device;
  if (FAILED(list->GetDevice(IID_PPV_ARGS(&device))))
    return;
  static bool ready = observe(device.Get(), list->GetType());
  if (frames <= 4 || frames % 600 == 0) {
    auto d = color->GetDesc();
    logLine("frame=%llu list=%p type=%u color=%p size=%ux%u resource=%llux%u "
            "format=%u state=%u observer=%d",
            frames, list, list->GetType(), color, width, height, d.Width,
            d.Height, d.Format, state, ready);
  }
  if (!ready)
    return;
  watched.store(list);
  auto* q=observed.load();
  if(!q || state!=12 || list->GetType()!=D3D12_COMMAND_LIST_TYPE_DIRECT) return;
  auto d=color->GetDesc();
  if(d.Width!=width || d.Height!=height || d.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT) return;
  static bool disabled=false, pressed=false, failed=false;
  bool down=GetAsyncKeyState(VK_F6)&0x8000;
  if(down && !pressed) {disabled=!disabled;logLine("F6 enabled=%d",!disabled);}
  pressed=down;
  if(disabled || failed || frames<30) return;
  if(!network) {
    network=new Inference;
    failed=!network->init(device.Get(),q);
  }
  if(!failed) failed=!network->run(list,color,width,height,frames);
  if(failed) logLine("inference disabled at frame=%llu",frames);
}
