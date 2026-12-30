# SceneData 资源化与实例化

SceneData 统一表示场景和预制体的数据，由加载、展开、资源解析三个阶段逐步准备。AssetManager 管理预制体及其依赖资源，SceneManager 根据准备好的数据创建运行时实体和组件。

接口返回 `Result<T>`，即 `std::expected<T, std::string>`。

## 加载入口与生命周期

| 入口 | 持有方式 | 用途 |
| --- | --- | --- |
| 资源数据库或资源 JSON 中登记的 SceneData | AssetManager 按 AssetHandle 加载和缓存 | 作为预制体被引用或直接实例化 |
| 直接打开的场景文件 | 调用方持有临时 SceneData | 准备并实例化后释放 |

两种入口使用相同的数据格式和准备流程。临时场景中的预制体引用通过 AssetManager 解析。运行时组件持有所需资源的引用，生命周期独立于加载时使用的 SceneData。

## 数据结构与阶段

SceneData 使用 EnTT registry 按类型存放组件数据，包含：

- 实体局部 ID 与数据实体的映射。
- 实体属性、组件数据和父子关系。
- 实体上的可选预制体引用及覆盖数据。
- 作为预制体使用时的根实体标识。
- 当前准备阶段。

```cpp
enum class SceneDataStage
{
    Parsed,    // 已反序列化并通过结构校验
    Expanded,  // 已展开预制体并应用覆盖
    Ready      // 已加载最终依赖资源
};
```

准备操作修改同一份 SceneData，并在每个阶段成功完成后推进状态。失败返回错误，调用方可以丢弃该份数据重新准备。Ready 数据可重复用于实例化。

校验按阶段分工，后续阶段依赖前面已经建立的约束：

- 私有 `validateParsed()`：检查实体映射、必要组件、父节点、父子环，以及已声明的 prefabRoot。`FromJSON` 在字段解析后执行一次，成功后标记 Parsed。
- `ValidatePrefab()`：对已校验的数据补充检查必须声明 prefabRoot。
- `ValidateExpanded()`：展开完成后检查没有残留 PrefabReference，并校验传动 Joint 引用的类型和端点；展开算法通过重映射已校验的子树保持层级合法性。
- `ValidateReady(requireSingleRoot)` 检查 Ready 状态。指定 `rootTransform` 时，以已声明的 `prefabRoot` 或根实体数量确认单根。

`Clone()` 保留源数据阶段。展开失败时保留输入数据及其阶段。手工构造或修改 `SceneData` 的调用方负责建立与 `FromJSON` 相同的参数和结构约束，并从 Parsed 阶段重新准备数据。运行时导出的快照直接进入 Ready 阶段。

### 组件 Data 的校验顺序

| 入口 | 数据准备顺序 |
| --- | --- |
| 场景与预制体文件 | `ValidateJSON(json)` → `Data(json)` → `Validate()` → 展开预制体并应用覆盖 → `ValidateAssets()` → 批量加载 → `ResolveAssets(loaded)` |
| `SceneManager::AddComponent(entity, type)` | `Data::Default()` 或 `Data{}` → `Validate()` → `ValidateAssets()` → `LoadAssets()` |
| `SceneManager::AddComponent(entity, data)` | `Validate()` → `ValidateAssets()` → `LoadAssets()` |

表中仅执行组件提供的步骤。需要显式资源的组件必须使用 Data 重载。校验失败通过 `Result` 返回，场景解析错误包含实体 ID 和组件类型。

- `ValidateJSON(json)` 在构造前检查必填字段、类型、数组长度和数值表示范围。转换时会丢失的输入信息也在此处检查，例如布局枚举名称和转换为余弦前的聚光灯角度。直接使用 JSON 构造函数的调用方须先执行此步骤。
- `Validate() const` 在构造后检查原生参数，包括有限性、有效枚举值、取值范围和字段关系。JSON 和 C++ 入口共享这些规则。仅包含资源引用或布尔开关的组件可以省略该接口。
- `ValidateAssets() const` 预检未解析的资源引用及其依赖。组件通过 `LoadAssets()` 或 `ResolveAssets(loaded)` 取得实际资源后检查兼容性，包括已解析的引用。刚体、Sensor 和角色控制器检查 Shape 的运动限制，Decal 检查材质布局，骨骼动画检查网格、骨骼、动画和关节遮罩的匹配关系。
- 跨实体约束在引用可用时检查。传动 Joint 的引用由 `ValidateExpanded()` 或 `PhysicsManager::ValidateJointReferences()` 检查。非空挂点名称要求直接父实体拥有对应骨骼和挂点。动态添加挂点组件时，`SocketAttachment::Create()` 先调用 `BindSocket()`。绑定成功后，`SceneManager` 才将组件写入 registry。绑定失败时，`AddComponent()` 返回错误。

常用参数约束如下，涉及浮点数的参数须为有限值。

| Data | 参数约束 |
| --- | --- |
| `CameraData` | 宽、高、宽高比和近裁剪距离为正，远裁剪距离大于近裁剪距离，视场角在 (0, π) 内 |
| 三种灯光 Data | 强度和半径非负。聚光灯 JSON 的角度在 [0, 180] 度内，内锥角不大于外锥角 |
| `AudioSourceData` | 衰减模式为 0 至 3，音量、音调、衰减系数和多普勒系数非负，距离满足 `0 <= minDistance <= maxDistance` |
| `RigidBodyData` | 运动类型和运动质量枚举有效，摩擦力非负，恢复系数在 [0, 1] 内，指定覆盖质量时质量为正 |
| `SensorData` | 运动质量枚举有效 |
| `CharacterControllerData` | 质量为正，最大强度、预测接触距离和填充距离非负，最大坡度在 [0, π/2] 内 |
| 导航组件 | 区域半尺寸非负，障碍物半尺寸为正，圆柱的 X、Z 半径相等。移动速度、加速度、停止距离非负。表面区域编号小于 64，跨网格连接要求 ID 非零、半径为正 |
| `SkeletonAnimatorData` | 逐个校验动画状态，关节遮罩按名称或索引指定，权重在 [0, 1] 内 |
| `CanvasData` | 参考分辨率为正，递归校验节点树、布局和节点属性，详见 [UI](ui.md) |
| `JointData<Settings>` | 根据关节类型检查端点、坐标轴、限位、弹簧和电机参数，详见 [Joint](joints.md) |

`TransformData(json)` 保留输入的四元数分量。`TransformData::Validate()` 要求位置与缩放有限，旋转四元数的长度平方有限且为正。场景和骨骼挂点读取时在校验后归一化旋转。直接实例化和排队实例化均校验根变换覆盖，并在应用前归一化旋转。

`ScriptStateData::FromJSON()` 独立校验脚本类名和状态对象，按脚本元数据编码状态并检查互操作数据长度。运行时导出入口校验返回的二进制。实例化时借用已有缓冲区。

### 预制体缓存

AssetManager 缓存只读的 Expanded 数据，其中已完成预制体内部的递归展开和覆盖。引用时将缓存内容复制到目标 SceneData，重映射实体并应用当前引用的覆盖，再解析最终资源依赖。调用方可复用准备好的结果。

缓存记录展开时依赖的预制体句柄。资源重新加载时，使其自身及所有传递依赖它的展开缓存失效，后续加载重新构建；已创建的运行时实体保持当前状态。

场景展开、缓存访问和资源发布在主线程执行。`PrepareSceneData` 同步返回；资源解析期间由工作线程完成文件读取、CPU 解码和 GPU 资源创建与上传，主线程等待加载完成并解析资源引用，成功后将数据标记为 Ready。

AssetHandle 标识资源，局部 ID 标识一份 SceneData 内的实体，运行时 entt::entity 标识 SceneManager 中的实体。展开和实例化分别建立各自的实体映射。

## 资源引用

组件数据通过统一的 AssetRef 表示资源引用：

```cpp
AssetRef<T> reference(handle);
reference.Handle();             // 序列化标识
reference.Get();                // 已解析的 shared_ptr
reference.SetHandle(newHandle); // 更换句柄并清空指针
reference.Resolve(asset);   // 填充解析结果
reference.SetAsset(asset); // 从运行时资源提取句柄和指针
```

反序列化只设置句柄，资源解析阶段填充指针，序列化始终输出句柄。替换句柄时同步清空旧指针，资源访问使用已经解析的指针。

`handle == 0` 表示空引用，是否允许为空由组件决定。非零句柄解析失败时返回错误。复制已解析的 AssetRef 共享资源所有权；动画播放进度等实例状态由运行时组件分别持有。

RenderableObjectData、SkeletonAnimatorData、AudioSourceData、RigidBodyData、SensorData、CharacterControllerData，以及 CanvasData 节点树中的 UITextData，其材质、网格、骨骼、动画、音频和物理形状引用均采用这一类型。实体对预制体的引用使用 `AssetRef<const SceneData>`，只读访问缓存数据。

## 预制体展开与覆盖

实体的预制体句柄为空时，按其数据创建独立实体；句柄非零时，展开对应 SceneData 并应用当前实体上的覆盖。

普通场景允许多个根。作为预制体使用的 SceneData 声明一个根，全部实体属于该根的子树。

展开一个引用的步骤：

1. 获取被引用预制体的 Expanded 缓存；缓存缺失时递归展开并缓存成功结果。
2. 将预制体根映射到当前引用实体，为其他实体分配目标数据实体和局部 ID。
3. 重映射预制体内部父子关系，根使用引用实体的父节点。
4. 应用引用实体上的属性和组件覆盖。
5. 保留当前场景中挂在引用实体下的附加子实体。

覆盖规则如下：

| 数据 | 合并规则 |
| --- | --- |
| name、static、transform | 显式提供则替换，否则继承 |
| 普通组件 | 按组件类型匹配，存在则整体替换，否则添加 |
| 脚本 | 按 className 匹配，存在则替换完整状态，否则添加 |

引用实体保留属性是否出现的信息，例如 `static: false` 表示明确覆盖。组件内部缺省字段采用该组件的默认值。同实体同类脚本最多一个，脚本状态须符合对应元数据。

Transform 覆盖替换根的完整 local transform；内部子实体保留各自的 local transform。

展开通过当前递归路径检测循环引用，同一预制体的多次引用分别建立映射。创建运行时实体前，校验重复 ID、父节点有效性、父子环和预制体根；错误包含资源、实体及引用路径。

支持根属性覆盖、整组件覆盖和附加子实体。内部子实体覆盖、继承内容删除和字段级覆盖尚未实现。

## 数据准备接口

以下接口由 AssetManager 提供，负责获取数据、展开预制体和加载最终依赖：

```cpp
// 获取只读 Expanded 数据，缓存缺失时加载并展开。
Result<std::shared_ptr<const SceneData>> LoadSceneData(AssetHandle handle);

// 读取普通场景文件，返回调用方持有的 Parsed 数据。
Result<SceneData> LoadSceneFile(const std::filesystem::path& path);

// 统一执行展开和最终资源解析。
Result<void> PrepareSceneData(SceneData& data);

Result<void> InvalidateSceneData(AssetHandle handle);
Result<std::shared_ptr<const SceneData>> ReloadSceneData(AssetHandle handle);
```

PrepareSceneData 按当前阶段执行展开和资源解析，Ready 数据直接返回成功。展开和资源解析分别由私有 expandSceneData、resolveSceneAssets 实现。依赖资源在覆盖完成后加载，仅解析最终组件数据中的引用。资源解析完成后，PrepareSceneData 将场景 registry 和直接父实体传给 `SocketAttachmentData::Validate`，由组件数据校验父实体具有 SkeletonAnimator 且包含指定挂点；全部成功后将数据标记为 Ready，校验失败时保留 Expanded 阶段。

`resolveSceneAssets` 逐个调用有资源依赖的组件的 `ValidateAssets()` 和 `ConstructAssetLoadBatch(LoadBatch&) const`。Canvas 和 UI 节点递归收集子节点依赖。全部预检通过后才发起批量加载。等待并确认所有结果成功后，`ResolveAssets(const BatchResult&)` 填充引用并执行兼容性检查。收集到解析期间引用须保持不变，批量结果须包含收集的所有未解析引用。已解析引用和空的可选引用保持原值。

`AssetManager::ValidateMesh(handle)`、`ValidateMaterial(handle)` 和 `ValidatePipeline(handle)` 等接口只读检查资源记录和文件。材质预检检查纹理和图形管线，管线预检根据 `isCompute` 检查计算着色器或顶点/片元着色器。文件存在检查不保证资源内容可被解码，实际加载仍可能失败。文件读取、纹理解析、SPIR-V 反射、着色器阶段或描述符冲突、管线创建等错误通过 `Result` 返回，包含资源 ID、路径或依赖位置。

`AsyncBatchLoad` 将材质展开为纹理和管线，再将管线展开为着色器。同一批次中相同类型和句柄的请求只提交一次。管线任务排在对应着色器的工作队列中，使用完成的着色器创建管线。`WaitAsyncBatchLoad` 返回的 `BatchResult::pipelines` 和 `materials` 分别保存管线与材质的加载结果。取消整个批次时将展开后的批次传给 `CancelAsyncBatchLoad`。其他批次仍在使用的依赖会继续加载。

缓存只发布完整加载的资源。异步失败后可通过 `AsyncLoadXXX` 或 `AsyncBatchLoad` 重试，已成功加载的独立依赖保留在缓存中。组件通过 `ResolveAssets` 将批量加载结果写回 `AssetRef`，独立加载路径通过 `LoadAssets()` 调用 `AssetManager::LoadXXX(handle)` 并写回引用。

缓存数据通过 `Clone()` 复制为可修改的 SceneData，再调用 PrepareSceneData。ReloadSceneData 清除自身及传递依赖缓存，并立即重建指定资源；其他受影响资源在下次请求时重建。缓存失效由调用方显式触发，旧 shared_ptr 持有的快照继续有效。InvalidateSceneData 在读取所有受影响的资源记录成功后才清理缓存和依赖关系；读取失败返回错误并保留原缓存及依赖关系，ReloadSceneData 将该错误传给调用方。

ScriptStateData 持有 className 和二进制状态，预制体复制和 SceneData 快照使用这一数据表示。文件读取时由 FromJSON 按脚本元数据编码，文件输出时由 ToJSON 转回 JSON。SceneData::ToJSON 返回 Result，以传播类型缺失或二进制无效等错误。脚本元数据必须在读取含脚本的场景文件前加载。

## 运行时实例化

```cpp
struct InstantiateOptions
{
    entt::entity parent = entt::null;
    std::optional<TransformData> rootTransform;
};

// SceneManager 接口。
Result<void> Instantiate(
    const SceneData& data,
    const InstantiateOptions& options);
```

Instantiate 接受 Ready 数据，要求脚本数据已经在读取或导出入口通过校验；后续复制或修改必须保持脚本类型与二进制数据有效。parent 为空时挂到世界根，否则挂到指定的有效且未进入待销毁状态的实体。rootTransform 用于单根数据：提供时替换根的 local transform，省略时保留数据中的值。多根场景的各根使用各自的 local transform。

实例化顺序：

1. 检查场景管理器、Ready 阶段、父实体、根变换覆盖及其单根条件。
2. 分配本批全部实体，建立数据实体到运行时实体的映射。
3. 建立父子关系和外部挂接，计算世界变换。
4. 创建全部原生组件，注册到渲染、物理、音频等系统。各系统在注册时检查自身的容量等限制。
5. 创建并注册本批全部 C# 脚本。
6. 运行模式下先启动本批原生组件，再启动本批脚本；编辑模式下由进入运行的入口统一启动。实例化完成后返回成功状态。

每次实例化创建独立的实体和组件状态。分配实体前的检查失败时，`Instantiate` 返回错误。批量创建阶段没有回滚机制，原生组件的 `Create` 或 `ScriptManager::Load` 返回错误时，引擎记录错误并退出。Start 的调用规则见 [组件与系统的生命周期](script/lifecycle.md)，其外部副作用由脚本负责。

场景格式、引用、脚本编码和缺失资源在数据读取、展开及资源解析期间校验。C# 脚本创建异常遵循未处理异常行为。Mesh 文件读取和二进制格式校验、纹理文件读取及解码、shader 文件读取及反射和接口合并、骨骼和动画文件打开及类型标签检查、字体文件读取及 FreeType 加载失败通过 Result 返回。音频资源记录和路径错误、音频文件读取失败、解码接口返回的错误及零帧结果通过 Result 返回。Vulkan 管线创建失败通过 `Result` 返回。使用 `SYNMER_VK_CHECK` 的 GPU 资源创建操作失败时引擎退出。引擎必需的内置资源加载失败由调用方终止运行。

数据实体到运行时实体的映射仅用于实例化内部，完成后释放。销毁通过 DestroyEntity 发起延迟销毁请求，按当前子树规则回收，具体顺序见 [组件与系统的生命周期](script/lifecycle.md)。

## 场景保存

ExportAllEntities 导出运行时的扁平场景快照。保留预制体引用与覆盖结构的编辑保存，需要编辑器持有源场景文档或实例来源信息。

导出时，C++ 通过 `ScriptManager::GetEntityScriptsData` 获取 C# 实例的当前导出字段，并保存为二进制 ScriptStateData。编辑器在导出和 `SceneData::ToJSON` 均成功后调用 `SaveJSON`。该函数返回 `Result<void>`，先创建同目录的 `.tmp` 文件，写入并关闭成功后替换目标文件；打开、写入、关闭或替换失败时返回错误并保留原文件。已有 `.tmp` 文件不会被覆盖；本次创建的临时文件在失败时尝试清理，清理失败也包含在错误信息中。编辑器记录保存错误。编辑器脚本字段编辑与写回尚未实现。

## 文件格式与使用

场景使用 `objects` 数组。实体的 `prefab` 字段保存 SceneAsset 句柄，预制体文件的 `prefabRoot` 指定根实体局部 ID。Transform 使用 `pos`、`scl`、`rot` 字段，四元数顺序为 x、y、z、w。

```json
{
  "prefabRoot": 1,
  "objects": [
    {"id": 1, "name": "Enemy", "static": false, "components": []},
    {"id": 2, "parent": 1, "prefab": 1024, "name": "Weapon"}
  ]
}
```

直接加载场景文件使用 `LoadSceneFile → PrepareSceneData → Instantiate`。按句柄生成预制体使用 `LoadSceneData → Clone → PrepareSceneData → Instantiate`，每一步检查返回的错误。

## 异步实例化与验证

C# 通过 `SceneManager.InstantiatePrefab(handle, position, rotation, scale, parent)` 提交请求，返回值表示是否成功入队。运行帧在销毁处理之后、脚本 Update 之前处理当前请求快照，Start 中新增的请求留到下一运行帧。暂停期间保留请求，退出时清空。父节点在入队和执行时分别检查。加载、准备或实例化前检查失败时记录日志并继续处理下一条请求。编辑器保存预制体后可接入 ReloadSceneData。

交互测试配置为 `tests/cfg/test_prefab.json`，场景和球体预制体位于 `tests/scene/test_prefab_scene.json`、`tests/scene/test_ball_prefab.json`。从仓库根目录运行 `out/engine.exe tests/cfg/test_prefab.json`；每次左键按下生成一个带刚体的球，Esc 退出。

验证同一预制体多次实例化、嵌套引用、根组件覆盖、指定父节点与变换、循环引用及缺失资源报错。销毁其中一个实例后，其他实例和缓存源数据应保持正确；释放临时 SceneData 后，运行时组件应继续正常工作。
