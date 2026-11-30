# 弹出面板首帧卡顿（已修）：共享玻璃着色器对象

## 现象

打开任何弹层（开始菜单、控制中心、托盘、悬停标签）玻璃慢半拍才出现。
日志（`%LOCALAPPDATA%\Atrium\logs\core.log`）:

    render: slow glass for Atrium Start: 1156.4 ms (renderer created in 5.5 ms, backdrop 0.2 ms, present 1150.7 ms)

分段计时后定位到 `draw`：`swap 0 ms`、`mips 0 ms`，连 86×58 的悬停标签也要 890 ms。

## 根因

每个弹层窗口都会新建一个 `GlassRenderer`，而它的构造函数里用
`CreateVertexShader/CreatePixelShader` **新建了一套着色器对象**。Intel 的 HD 4600
驱动是在“新的着色器对象第一次 Draw”时才 JIT 编译机器码，玻璃像素着色器又很大，
于是每个新弹层都要重新付一次约 1 秒的编译。像素数与此无关（86×58 一样慢）。

## 修法

按设备共享一套着色器对象（着色器不可变，共享安全）；常量缓冲、采样器、混合/
光栅状态仍留在各自的 renderer 里。第一个使用者（启动时的玻璃栏）付一次 JIT，
之后所有弹层直接复用。

`native/core/render/glass_renderer.cpp`，匿名命名空间里加：

```cpp
struct SharedShaders {
    winrt::com_ptr<ID3D11VertexShader> vs;
    winrt::com_ptr<ID3D11PixelShader> ps, basicPs, edgePs;
    winrt::com_ptr<ID3D11ComputeShader> cs;
};

struct ShaderCacheEntry {
    winrt::com_ptr<ID3D11Device> device; // keeps the address unique while the shaders live
    SharedShaders shaders;
};

std::mutex g_shaderMutex;
std::vector<ShaderCacheEntry> g_shaderCache;

SharedShaders SharedShadersFor(ID3D11Device* device)
{
    std::lock_guard lock(g_shaderMutex);
    for (const auto& entry : g_shaderCache)
        if (entry.device.get() == device)
            return entry.shaders;
    SharedShaders s;
    Check(device->CreateVertexShader(g_GlassVS, sizeof(g_GlassVS), nullptr, s.vs.put()));
    Check(device->CreatePixelShader(g_GlassPS, sizeof(g_GlassPS), nullptr, s.ps.put()));
    Check(device->CreatePixelShader(g_GlassBasicPS, sizeof(g_GlassBasicPS), nullptr, s.basicPs.put()));
    Check(device->CreatePixelShader(g_BackdropEdgePS, sizeof(g_BackdropEdgePS), nullptr, s.edgePs.put()));
    Check(device->CreateComputeShader(g_CompareCS, sizeof(g_CompareCS), nullptr, s.cs.put()));
    ShaderCacheEntry entry;
    entry.device.copy_from(device);
    entry.shaders = s;
    g_shaderCache.push_back(std::move(entry));
    return s;
}
```

构造函数里那五行 `Create*Shader` 换成：

```cpp
    auto* dev = gpu_.device.get();
    {
        const SharedShaders shared = SharedShadersFor(dev);
        vs_ = shared.vs;
        ps_ = shared.ps;
        basicPs_ = shared.basicPs;
        edgePs_ = shared.edgePs;
        cs_ = shared.cs;
    }
```

## 实测（i5-4460 + HD 4600）

| | 修前 | 修后 |
| --- | --- | --- |
| 开始菜单 1016×752 首帧 | ~1150 ms | < 20 ms |
| 控制中心 364×590 首帧 | ~1100 ms | 33 ms |
| 悬停标签 86×58 首帧 | ~890 ms | < 16 ms（不再触发慢日志） |

启动时玻璃栏自己的首帧仍要付一次 JIT（约 1–2 秒，且发生在前 30 秒的启动开销里），
之后所有弹层都走缓存。

## 注意

- 缓存按 `ID3D11Device*` 分桶；条目里持有设备的 com_ptr，防止设备重建后地址复用
  拿到已释放的着色器。
- 常量缓冲 `cb_`/`cmpCb_` 等仍然是每个 renderer 自己的，不要在设备间共享可变资源。
