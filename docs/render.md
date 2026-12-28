## 总述

`FrameGraph` 根据各个 Pass 声明的输入和输出管理资源与同步。`ShaderModuleSet` 通过 SPIRV-Reflect 获取着色器的资源布局。各个 Pass 和管理器创建 `Pipeline`，并在录制命令时绑定实际资源。

### 使用 Vulkan 特性

- bindless
- dynamic rendering
- buffer device address
- mesh shader?

### 参考资料

https://developer.nvidia.com/blog/vulkan-dos-donts/
https://docs.vulkan.org/guide/latest/synchronization_examples.html
https://docs.vulkan.org/spec/latest/chapters/synchronization.html
https://docs.vulkan.org/guide/latest/extensions/VK_KHR_synchronization2.html

### 坑

如何区分 VARIABLE DESCRIPTOR COUNT
https://www.reddit.com/r/vulkan/comments/1jelm0z/spirvreflect_and_bindlessruntime_arrays/
https://github.com/KhronosGroup/SPIRV-Cross/issues/2171#issuecomment-1607198720

### 资源管理及绑定

`ShaderModuleSet::Create` 根据 SPIR-V 反射结果创建描述符集布局和 `VkPipelineLayout`。`synmer::render::Pipeline` 持有着色器集合的共享引用，独占一个 `VkPipeline`。使用同一着色器集合的管线通过 `GetPipelineLayout()` 取得相同的布局。

- 图形管线使用 `Pipeline(shader, vertexAttributeSizes, vertexInputRate, pipelineInfo)`。Pass 通过 `VkGraphicsPipelineCreateInfo` 指定附件格式和深度、混合等状态。管线在配置副本上补全默认状态。调用 `Bind(commandBuffer)` 后，由 Pass 或 `DrawSubmitter` 绑定描述符集、提交推送常量并绘制。
- 计算管线使用 `Pipeline(shader)`。调用 `Dispatch(commandBuffer, descriptorSets, dim3)` 时，管线自动绑定自身和从 set 0 开始的描述符集，再按 `dim3` 指定的工作组数量执行。需要推送常量时使用 `Dispatch(commandBuffer, descriptorSets, constants, dim3)`，数据须匹配着色器的推送常量块。对图形管线调用 `Dispatch`，或向未声明推送常量块的计算着色器传入非空常量指针，都会触发致命错误。

`Material` 保存着色器、纹理、绑定信息和推送常量数据。例如 `GBufferPass` 按材质分别缓存普通网格和蒙皮网格的管线与材质绑定。`SkyboxManager` 通过 `Pipeline::CreateDescriptorSet(0)` 分配 LUT 计算所需的描述符集。

## Frame Graph 备忘

两条执行线：

- graphics
- compute：执行 compute shader
- transfer 传输队列

### 编译过程：

- 标记 valid：

  - 找到所有输出为 targetResources 的 Task 节点标记为 valid
  - 迭代找到所有 valid 节点的输入资源的输出节点标记为 vaild

- 排序：
  - 收集第一批入度为 0 的 Task
  - 迭代把入度为 0 的 Task 的所有出边去掉

### 同步方法

对于使用同一资源的前后两个 Task：

- Queue 不同：Semaphore 同步:
  - 后面一个读：需要 Barrier 进行所有权转移
  - 后面一个写：不需要 Barrier
- Queue 相同，Layout 不同：Layout Transfer
- Queue 相同，Layout 相同：
  - 两个都是读操作：无需特别处理
  - 其他情况：插入一个 Barrier
    所有 Task 共用一个 timelineSemaphore，每个 Task 以其自身在顺序列表中的下标为编号触发信号量

实际过程中：

- 外部资源的第一次使用（prevUsedRef==nullptr）：如果 Layout 不同，Image 需要做 Layout Transition
- prevUsedRef!=nullptr，收集属于同一个 prevUsedTask 的所有 prevUsedRef：
  - prevUsedTask 的 Type 和当前 Task 不同且不使用同一个队列：等待 prevUsedTask 对应的 timelineSemaphore，并对每个资源进行所有权转换
  - 其他情况：对每个资源除了 R-R 的情况插入一个 Barrier，Layout 不同则进行 Layout Transition

Task 运行结束后：

- 更新所有用到的资源的 lastUsed
- 如果存在 crossQueue 的资源，进行所有权转移并 signal Timeline Semaphore

### 注意事项

- Timeline Semaphore 不能重置
- 每个 Pass 对一个资源的操作都需要了解要对其进行的下一个操作以保证所有权转移可以正常进行，因此某一帧的最后一个操作也需要了解下一帧的第一个操作

### 坑

SYNC-HAZARD-WRITE-AFTER-READ error with swapchain acquisition and command buffer submission
https://stackoverflow.com/questions/77871832/sync-hazard-write-after-read-error-with-swapchain-acquisition-and-command-buffer
https://github.com/KhronosGroup/Vulkan-ValidationLayers/issues/7193#issuecomment-1875960974


## 场景组件与渲染资源

`CameraManager` 独立管理单例实例。`Renderer::Init` 在初始化渲染通道前调用 `CameraManager::Init()`，`Renderer::Dispose` 在销毁渲染通道后调用 `CameraManager::Dispose()`。调用方只能在此期间使用 `CameraManager::GetInstance()` 返回的指针。

`SceneManager::Init` 通过 `Renderer::BindRegistry` 将运行时 registry 传给 `CameraManager::BindRegistry`。`SceneManager::Reset` 调用 `Renderer::Reset`，后者等待渲染完成后调用 `CameraManager::Reset()`，清除当前相机选择、编辑器覆盖和帧同步状态，保留 registry 绑定。`SceneManager::Dispose` 在销毁 registry 前调用 `Renderer::BindRegistry(nullptr)` 解除绑定。

`RenderableObject`、`SkeletonAnimator` 和 `Decal` 保存显示用的模型矩阵。`SceneTransformSystem` 通过 `OnTransformed` 同步显示变换，包括刚体插值结果。灯光参数由 `LightManager` 持有，`LightManager::AddLight` 在注册时检查容量。

### 从场景收集绘制批次

`Renderer::Update(registry)` 在相机和灯光更新后，使用未抖动的显示相机矩阵为所有 `RenderableObject` 更新 `selectedLod`，再依次调用已配置通道的 `Prepare`。GBuffer、阴影和透明通道共享这一结果。

各通道直接遍历场景组件池，清空并复用自己的 `DrawBatch<DrawItem>`。批次借用的网格、模型矩阵、图元纹理索引和骨骼描述符集必须在本帧命令录制完成前保持有效。

| 通道 | 收集与提交规则 |
| --- | --- |
| GBuffer | 收集不透明和裁剪材质的 `RenderableObject` 以及 `SkeletonAnimator`。静态网格按相机视锥剔除，蒙皮网格的绑定姿态包围盒不足以覆盖动画姿态，直接加入批次。按材质管线状态和网格排序。 |
| Shadow | 收集开启投影的非混合物体和骨骼动画器。复用 GBuffer 上传的骨骼数据，保留相机视锥外的投影物体。批次排序一次，各级联、聚光灯和点光源各面分别筛选可见下标。 |
| Transparent | 收集可见的混合材质物体，按模型原点的视空间 Z 从远到近排序，同深度按实体 ID 排序。 |
| Decal | 筛选有材质、变换可逆且投影区域可见的贴花，按创建顺序混合。 |

`DrawView<DrawItem>` 引用一个批次。`Filter` 按批次顺序重建下标，`Sort` 只调整视图内的顺序。批次清空或重新排序后须重新筛选视图。阴影通道每次录制一层，逐层复用同一个视图的存储。

通道的 `Render` 设置附件、视口等状态，再调用 `DrawSubmitter::Submit` 录制批次或视图。提交器在相邻绘制的管线或材质状态变化时重新绑定，网格和索引类型决定顶点与索引缓冲的切换。材质管线和描述符集由通道按需创建并缓存。

单独移除 `RenderableObject`、`SkeletonAnimator` 或替换已有网格时，会等待 GPU 完成资源使用。按帧处理实体销毁请求时，整批实体在第一次释放这两类组件前共用一次等待。

### 创建与注册失败

- `Renderer::GetDecalPass()` 和 `Renderer::GetGBufferPass()` 在对应通道缺失时记录错误并终止运行。动态添加组件时也适用这一规则。
- `SkeletonAnimator::Create` 创建骨骼描述符集布局失败时终止运行。
- 混合材质需要透明渲染通道。缺少该通道时，`RenderableObject::Create` 和 `RenderableObject::SetMaterial` 返回错误。

## 相机选择与查询

通过 `synmer::render::CameraManager::GetInstance()` 获取相机管理器。管理器用 `entt::entity` 标识场景相机，每次查询时从 registry 取组件。

```cpp
auto *cameras = synmer::render::CameraManager::GetInstance();
cameras->SetCurrentCamera(entity);
const auto &camera = cameras->GetCameraInfo();
```

`SetCurrentCamera(entity)` 只接受带有 `Camera` 组件的实体，传入无效实体或其他实体时保持原选择。`GetCurrentCamera()` 在首次查询或当前相机失效时取 Camera 紧凑存储的首个实体。未绑定 registry 或组件池为空时返回 `entt::null`。此时若没有覆盖相机，显示和逻辑查询都使用默认相机。

- `GetCameraInfo()` 返回显示姿态的 `const CameraInfo &`。场景相机的显示数据由组件持有，参与刚体插值。相机切换、组件池结构变化或解除覆盖后，调用方须重新查询。
- `GetLogicalCameraInfo()` 按值返回使用最新逻辑 Transform 和当前投影参数生成的 `CameraInfo`，保留显示姿态。`Input.TryGetMouseRay` 用它查询当前物理世界。开启插值时，逻辑射线与延迟显示的画面可能存在偏移。
- `SetCameraOverride(camera)` 将覆盖数据交给管理器保存，显示和逻辑查询都使用该数据。覆盖期间可以选择场景相机。编辑器进入运行模式时调用 `ClearCameraOverride()`，恢复使用所选场景相机。

### 每帧渲染

渲染区域尺寸变化时，`CameraManager::OnWindowResize` 更新所有场景相机的投影。宽高比由相机的宽、高计算。

`Renderer::Update(registry)` 等待当前帧资源可用后，调用 `CameraManager::PrepareFrame` 更新相机缓冲。切换显示相机时重置 TAA 历史。相机参数或姿态变化后，管理器通过 `NeedsSync()` 通知灯光系统同步各在途帧的方向光阴影数据。

LOD、方向光阴影和编辑器拾取使用未抖动的显示相机。启用 TAA 时，每帧上传的 `CameraUniform` 包含抖动后的投影及其逆矩阵、上一帧未抖动的视图投影矩阵。GBuffer、贴花和透明通道在 `PrepareFrame` 后通过 `GetRenderViewProjection()` 读取与当前帧绘制一致的矩阵。

## TAA 的对象历史

启用 TAA 时，GBuffer 为支持运动矢量的绘制在场景 registry 中保存渲染私有的 `MotionHistory<Component>`。静态网格和骨骼动画器各自记录上次参与绘制的帧号、网格资源句柄、LOD 和矩阵下标。移除对应组件时同步清理历史。历史数据只用于运行时渲染，场景导出和脚本组件目录不包含它。

GBuffer 在剔除后按收集顺序写入当前帧的模型矩阵，下一帧通过 set 3、binding 0 的 SSBO 读取。矩阵下标与批次排序相互独立。当前模型矩阵通过 push constants 的字节 0 至 63 传入，字节 64 处的 `previousModelIndex` 指向上一帧的矩阵，材质和图元常量从字节 80 开始。首次绘制、上一帧缺席、网格句柄或 LOD 变化时，下标为 0，表示该绘制没有有效历史。

历史缓冲按 `MAX_FRAMES_IN_FLIGHT + 1` 个槽位轮换。第 N 帧写入的槽位供第 N+1 帧读取，复用时 `FrameGraph::Sync` 已等待该读取帧完成。关闭 TAA 时跳过对象历史更新和矩阵列表上传，保留下标 0 的零矩阵及运动附件以兼容 GBuffer 着色器布局。

贴花和半透明物体的颜色参与 TAA 合成，重投影沿用 GBuffer 的深度与运动信息。独立移动的贴花和半透明表面可能出现拖影。

## Deferred Rendering

### GBuffer 组织

|名称|格式|内容|备注|
|-|-|-|-|
|GBuffer0|R8G8B8A8_UNorm|BaseColor(rgb) + Occlusion(a)||
|GBuffer1|A2R10G10B10_UNormPack32|ViewNormal(rgb10-bit) + 预留标记(a)||
|GBuffer2|R8G8B8A8_UNorm|Metallic(r) + Roughness(g)||
|GBuffer3|R16G16B16A16_SFLOAT|运动信息|xy 为历史 UV 与当前抖动 UV 的差，z 为 `log2(1 + previousClip.w)`，w 为有效标记|

主深度附件同时用于深度测试和 shader 采样，创建时包含 `VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT`。深度采用 Vulkan 的 `[0, 1]` 范围、`LESS` 测试和清除值 `1`。读取方通过 Frame Graph 声明 shader 读取及相应布局转换。

`scene_depth.glsl` 使用点采样和当前相机的 `invProjection` 恢复正的视空间线性深度，背景返回 `0`。启用 TAA 时，该矩阵包含与当前深度一致的投影抖动。延迟光照、SSAO、decal、大气和 TAA 共用此读取约定；TAA 历史中的深度仍使用对数编码。

GBuffer 材质 fragment shader 的输出 location 为：`0` 底色和遮蔽、`1` 视空间法线、`2` 金属度和粗糙度、`3` 运动信息、`4` 线性 HDR 自发光颜色。自定义材质及导入生成的 shader 必须符合此布局并重新编译；无自发光的材质也必须在 location `4` 输出 RGB 零值，以正确覆盖被遮挡表面的自发光。

GBuffer pass 将 `HDRColorManager` 管理的当前 HDR color 作为第五个颜色附件，清除为 `(0, 0, 0, 1)`，随深度测试覆盖写入自发光 RGB 和 alpha `1`。延迟光照通过 Frame Graph 接入该 HDR 资源节点，以 `LOAD` 保留颜色并声明颜色附件读写访问，使用 RGB 加法混合叠加直接光照和间接光照，保持 alpha。自发光不受材质 AO、SSAO 或表面光照阴影衰减；合成后的 HDR 颜色继续参与大气、透明物体和后处理，亮部可产生 Bloom。

`test_render` 中的 `OrangeEmissiveMaterial` 使用 `emissive` 常量的 RGB 表示线性颜色、A 表示强度，默认强度为 `20`。

## TODO

实现 descriptor set 回收


## 资源更新流程规范

资源更新包括以下几个步骤：

- CPU数据更新：更新1份GPU Buffer，设置updateCnt=MAX_FRAMES_IN_FLIGHT
- GPU数据更新(SyncToGPU)：每一帧检查updateCnt，不为0就把数据拷贝到当前帧对应的GPU Buffer里
- 描述符集更新：在onTransientReady回调里更新
- 资源增删(UpdateResources)：每一帧在frameGraph->Sync之后和frameGraph->PrepareForExecute之前进行增删
- framegraph更新(UpdateFrameGraph)：每一帧在资源增删之后和frameGraph->PrepareForExecute之前进行更新
