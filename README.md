# DS2NeuralRenderer

为《黑暗之魂 II 原罪学者》的 DS2 Lighting Engine 实验性接入 lmxxf 的 AMD 神经渲染运行时。仅针对 Windows x64、RX 9070 XT 和实测的 DS2LE 路径。项目与 NVIDIA、AMD、FromSoftware 无隶属关系，AMD 上的第三方实现没有 NVIDIA 官方支持。

## 使用

保留 DS2LE 的路径追踪设置，抗锯齿选择 FSR。以 Game 为工作目录，用原有 `ds2sc_launcher.exe` 启动，确认语言提示，继续游戏。第 30 次满足条件的超分调用附近开始加载模型，首次可能停顿数秒。默认开启，按 **F6** 切换，重启恢复默认。`Game\NeuralRenderer.log` 记录队列、提交计数、运行时 GPU 耗时和开关状态。只出现 `frame=` 不能证明推理成功，检查 `submitted=` 持续增长且 `timing=1`。

游戏窗口有焦点时，按 F7 / F8 降低或提高迁移强度，按 Shift + F7 / F8 调整色彩混合。两者每次变化 5 个百分点，迁移范围 0–150%，色彩范围 0–100%。构建脚本只在临时源码副本里将运行时的迁移上限放宽到 1.5。超过 100% 会放大模型和原图的差异，可能产生过冲。降低色彩混合会保留更多游戏色相，亮度变化仍可见。F6 用于对比原图。

F9 依次切换 1× 完整模型单遍、2×、3×、0.5× 小模型单遍，再回到 1×。倍率是上游模式名，不能换算成帧率，3× 可能使用预测。F10 恢复 1×、迁移 150%、色彩 0%，同时开启效果。`Game\NeuralRenderer.ini` 自动保存 `[Look]` 下的 `Model`（0 代表小模型）、`Detail`、`Color`。首次切换模型可能停顿。升级需同时替换代理和运行时。

退出游戏后，移走代理 `amd_fidelityfx_loader_dx12.dll`，将同目录的原库 `OriginalFfx.dll` 改回 `amd_fidelityfx_loader_dx12.dll` 即可停用。独立运行时和资源随后可移走。不要覆盖原库备份。

## 实现与限制

`Bridge.cpp` 转发五个 FidelityFX API，识别超分提交。`Renderer.cpp` 用 MinHook 观察 D3D12 队列，首次放行。`Inference.h` 在实际 DIRECT 队列提交本帧编码，排入 HIP 推理，在重置后的列表录制解码，将结果写回颜色纹理并恢复状态，由原 FSR 继续处理。下一帧等待上一轮 GPU 工作完成才能复用分配器。这个同步会影响整帧性能。

实测输入为 1708 × 960 RGBA16F，状态为 PIXEL_COMPUTE_READ，曝光为空。网络使用游戏内部颜色，未传入深度、法线或运动矢量。默认使用完整模型单遍。没有桌面捕获，也无需 OptiScaler、ReShade。仅支持此单队列、单列表、固定设备环境。设备重建、运行中切换分辨率、跨场景长时间稳定性和多人连接未验证。请备份存档，不要用于官方联机。

在如蜜读档实测，FSR 输出 2560 × 1440，推理提交超过 5,000 帧。关闭 F6 后 FSR 帧号继续增长，推理计数暂停，重新打开后恢复。示例日志如下。

```text
submitted=120 timing=1 gpu_ms=4.724 measured_frame=148
submitted=480 timing=1 gpu_ms=4.625 measured_frame=508
F6 enabled=0
F6 enabled=1
submitted=1920 timing=1 gpu_ms=4.604 measured_frame=4244
```

`gpu_ms` 只表示网络耗时。此环境原始 FSR 为 4.1.2，代理实测为 4.1.0。DS2LE 在安装前后都记录过 SceneBVH CopyCompactionError。

## 从源码构建

使用 Visual Studio 2026 的 x64 Native Tools 命令提示符和 Windows SDK。在独立依赖目录中放入以下两个源码树。

- `Lmxxf` 使用 [lmxxf 的 AMD 移植源码](https://github.com/lmxxf/dlss5-on-amd-9070xt-porting/tree/6035309877105209af43a6c4f3003656bbfd45aa)，由 Kien 等贡献，MIT。复用其 ABI、HIP 运行时和模型加载实现。
- `minhook-1.3.4` 使用 [Tsuda Kageyu 的 MinHook](https://github.com/TsudaKageyu/minhook/tree/v1.3.4)，用于观察命令队列。发布二进制时需保留其 LICENSE.txt 及第三方许可。

在本仓库运行，示例依赖目录为 `D:\DS2Lab`。

```bat
BuildRuntime.cmd D:\DS2Lab
Build.cmd D:\DS2Lab
```

退出游戏，先核实 `Game\amd_fidelityfx_loader_dx12.dll` 是原始 AMD 库，重命名为 `OriginalFfx.dll`。将依赖目录的 `Build\amd_fidelityfx_loader_dx12.dll` 和 `LmxxfNrRuntime.dll` 复制到 Game。配套使用上游 0.46 游戏内包的 `DLSS5-AMD\native-game-tiled-assets`，保留 HIP、small、着色器和权重目录结构。仅使用有权使用的资源。不要把整包覆盖进游戏目录。驱动需提供 HIP 运行时。

资源结构参考 [AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) 2.4.0。感谢 Ganaboy 的 DS2 Lighting Engine。本仓库不分发游戏、模组、厂商 DLL、模型、存档或抓帧。
