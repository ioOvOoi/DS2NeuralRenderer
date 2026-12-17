<div align="center">

# DS2 Neural Renderer

**黑暗之魂 II · 原罪学者**　 /　 AMD 神经渲染实验

[实机对比](#如蜜的夕阳)　·　[快捷键](#游戏内调节)　·　[技术原理](#技术原理)　·　[构建](#从源码构建)

</div>

我想看看，用一张 RX 9070 XT 跑《黑暗之魂 II》，开着路径追踪，再加上 DLSS 5 的 AMD 社区移植版，如蜜会变成什么样？

我把 [lmxxf 的神经渲染运行时](https://github.com/lmxxf/dlss5-on-amd-9070xt-porting) 接进了游戏。站在篝火旁按一下 **F6**，就能来回看两种画面，路径追踪和 FSR 始终开着。

## 如蜜的夕阳

| 关闭神经渲染 | 开启神经渲染 |
| :---: | :---: |
| ![如蜜原画面](Screenshots/MajulaOff.jpg) | ![如蜜开启神经渲染](Screenshots/MajulaOn.jpg) |
| ![关闭时的盔甲](Screenshots/ArmorOff.png) | ![开启时的盔甲](Screenshots/ArmorOn.png) |

全景里差别很轻微。点开第二排，看看背甲上的鳞片和披风的褶皱。两张图在同一机位先后截取，火焰和角色动作会有变化。

实拍使用 **1× 完整模型**，迁移强度 **75%**，色彩 **50%**。查看 2560 × 1440 大图　[关闭](Screenshots/MajulaOff.jpg) · [开启](Screenshots/MajulaOn.jpg)

> 这里提供源码，模型和运行时需另行准备。仅在 Windows x64、RX 9070 XT 和 DS2 Lighting Engine 路径追踪版上实测。这是社区移植实验，未经 NVIDIA 官方支持，与 NVIDIA、AMD、FromSoftware 无隶属关系。

## 游戏内调节

| 按键 | 作用 |
| --- | --- |
| **F6** | 开关神经渲染，重启后默认开启 |
| **F7 / F8** | 降低或提高迁移强度，范围 0–150% |
| **Shift + F7 / F8** | 调整色彩混合，越低越接近游戏原色，范围 0–100% |
| **F9** | 依次切换 1×、2×、3×、0.5× 小模型 |
| **F10** | 开启效果并恢复 1×、强度 150%、色彩 0% |

每次调节 5 个百分点，设置自动保存到 `Game\NeuralRenderer.ini`。强度超过 100% 可能放大闪烁。模型倍率不代表帧率，3× 可能使用预测，首次切换可能停顿。

<details>
<summary>启动、日志检查与还原</summary>

保留 DS2LE 的路径追踪设置，抗锯齿选择 FSR。以 Game 为工作目录，用原有 `ds2sc_launcher.exe` 启动，确认语言提示，继续游戏。第 30 次满足条件的超分调用附近开始加载模型，首次可能停顿数秒。默认开启，按 **F6** 切换，重启恢复默认。`Game\NeuralRenderer.log` 记录队列、提交计数、运行时 GPU 耗时和开关状态。只出现 `frame=` 不能证明推理成功，检查 `submitted=` 持续增长且 `timing=1`。

退出游戏后，移走代理 `amd_fidelityfx_loader_dx12.dll`，将同目录的原库 `OriginalFfx.dll` 改回 `amd_fidelityfx_loader_dx12.dll` 即可停用。独立运行时和资源随后可移走。不要覆盖原库备份。

</details>

## 技术原理

**路径追踪画面 → 神经渲染 → FSR 超分**

插件在 FSR 放大画面之前读取游戏内部的颜色纹理，交给显卡上的模型处理，再写回同一张纹理。模型只接收颜色，没有使用深度、法线或运动矢量。

<details>
<summary>查看 D3D12 队列、实测数据与限制</summary>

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

构建脚本只在临时源码副本里将迁移强度上限放宽到 1.5。配置的 `[Look]` 下保存 `Model`（0 为小模型）、`Detail`、`Color`。升级时同时替换代理和运行时。

</details>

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

资源结构参考 [AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) 2.4.0。感谢 Ganaboy 的 DS2 Lighting Engine。本仓库不分发游戏、模组、厂商 DLL、模型、存档或 GPU 抓帧文件。
