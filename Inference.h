#pragma once

// 仅用于 DS2LE 的单条 DIRECT 列表。分开提交编码和解码，让 HIP 在两者之间排队。
struct Inference {
  LmxxfNrApi api{};
  void (*selectModel)(unsigned)=nullptr;
  void *ctx = nullptr;
  ComPtr<ID3D12CommandAllocator> allocator;
  ComPtr<ID3D12Fence> fence;
  ComPtr<Queue> queue;
  UINT64 completed = 0;
  bool ok(int status, const char *step) {
    if (!status)
      return true;
    char error[1024]{};
    if (api.GetLastError)
      api.GetLastError(error, sizeof error);
    logLine("%s failed %d %s", step, status, error);
    return false;
  }
  bool init(ID3D12Device *device, Queue *q) {
    queue = q;
    auto module = LoadLibraryW(L"LmxxfNrRuntime.dll");
    auto get = reinterpret_cast<decltype(&LmxxfNrGetApi)>(
        GetProcAddress(module, "LmxxfNrGetApi"));
    selectModel=reinterpret_cast<decltype(selectModel)>(GetProcAddress(module,"SelectModel"));
    if (!get || !selectModel) {
      logLine("runtime unavailable %u", GetLastError());
      return false;
    }
    selectModel(controls.model);
    api.struct_size = sizeof api;
    if (!ok(get(LMXXF_NR_ABI_VERSION, &api), "ABI"))
      return false;
    wchar_t path[MAX_PATH];
    auto n = GetFullPathNameW(L"DLSS5-AMD\\native-game-tiled-assets\\HIP",
                              MAX_PATH, path, nullptr);
    if (!n || n >= MAX_PATH)
      return false;
    LmxxfNrCreateInfo create{sizeof create, device, q, path, 0};
    if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                              IID_PPV_ARGS(&allocator))) ||
        FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE,
                                   IID_PPV_ARGS(&fence))))
      return false;
    logLine("prepare session");
    return ok(api.Create(&create, &ctx), "Create") &&
           ok(api.PrepareSession(ctx), "PrepareSession");
  }
  bool run(List *list, Resource *color, unsigned width, unsigned height,
           UINT64 frame) {
    // 上次消费者已由游戏提交。先等其完成，再复用分配器和私有输出。
    if (completed) {
      if (FAILED(queue->Signal(fence.Get(), completed)) ||
          FAILED(fence->SetEventOnCompletion(completed, nullptr)) ||
          FAILED(allocator->Reset()))
        return false;
    }
    constexpr auto read = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE |
                          D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    LmxxfNrFrameInfo f{};
    f.struct_size = sizeof f;
    f.session_id = 1;
    f.frame_id = f.list_generation = frame;
    f.command_list = list;
    f.color = color;
    f.color_width = width;
    f.color_height = height;
    f.color_state = read;
    f.flags=LMXXF_NR_FRAME_FLAG_STRENGTH;
    f.transfer_strength=controls.detail/100.f;
    f.color_strength=controls.color/100.f;
    f.model_scale=f.pre_exposure=f.exposure_scale=1.f;
    if(controls.changed) selectModel(controls.model);
    LmxxfNrJob job{sizeof job};
    if (!ok(api.PrepareFrame(ctx, &f, &job), "PrepareFrame"))
      return false;
    if(controls.changed) {
      char status[2048]{};
      api.GetStatus(ctx,status,sizeof status);
      logLine("model=%d detail=%d color=%d %s",controls.model,controls.detail,controls.color,status);
      controls.changed=false;
    }
    auto *output = static_cast<Resource *>(job.private_output);
    if (!output || output->GetDesc().Format != color->GetDesc().Format ||
        !ok(api.RecordInputs(ctx, job.handle, list), "RecordInputs")) {
      api.CancelUnsubmitted(ctx, job.handle);
      return false;
    }
    if (FAILED(list->Close()))
      return false;
    ID3D12CommandList *producer = list;
    submit(queue.Get(), 1, &producer);
    if (FAILED(list->Reset(allocator.Get(), nullptr)))
      return false;
    if (!ok(api.EnqueueHip(ctx, job.handle, queue.Get()), "EnqueueHip") ||
        !ok(api.RecordOutputs(ctx, job.handle, list), "RecordOutputs"))
      return false;
    D3D12_RESOURCE_BARRIER b[2]{};
    b[0].Transition = {output, 0,
                       D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                       D3D12_RESOURCE_STATE_COPY_SOURCE};
    b[1].Transition = {color, 0, read, D3D12_RESOURCE_STATE_COPY_DEST};
    list->ResourceBarrier(2, b);
    list->CopyResource(color, output);
    for (auto &x : b)
      std::swap(x.Transition.StateAfter, x.Transition.StateBefore);
    list->ResourceBarrier(2, b);
    pending = job.handle;
    return true;
  }
  void *pending = nullptr;
  void retire() {
    if (!pending)
      return;
    if (!ok(api.Retire(ctx, pending), "Retire"))
      return;
    pending = nullptr;
    ++completed;
    LmxxfNrTimings t{sizeof t};
    api.GetTimings(ctx, &t);
    if (completed <= 5 || completed % 120 == 0)
      logLine("submitted=%llu timing=%u gpu_ms=%.3f measured_frame=%llu",
              completed, t.valid, t.network_ms, t.frame_id);
  }
};
