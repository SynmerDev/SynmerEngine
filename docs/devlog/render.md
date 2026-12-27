# render 分支的修改日志

不是正式的设计文档，语言组织比较随意，版本和日志按时间顺序排列，标题下方的日志**不是**标题所示版本进行的修改

## f0297deb85cf742697d1f5675510db6c070707e1 glyph data refactor

让codex在frame graph里加了个profile，实现相当顺利，结果发现gen_sky_lut和gen_sky_ibl_lut这两个task占了运行时间的大头，这两个task加上light_culling是仅有的三个占用compute queue的，结果里面两个占了大头，确实实现的时候没咋注意shader本身和调用时机的优化。

某一帧test_render的原始profile日志：
```
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] frame=1318 task_count=14
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] task=gen sky lut queue=1 gpu_task=0.113 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.029 ms
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] task=light culling queue=1 gpu_task=0.008 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.007 ms
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] task=shadow pass queue=0 gpu_task=0.082 ms pre_barrier=0.001 ms post_barrier=0.000 ms cpu_record=0.290 ms
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] task=gbuffer pass queue=0 gpu_task=0.027 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.094 ms
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] task=gen sky ibl lut queue=1 gpu_task=1.179 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.028 ms
[2026-07-22 01:48:01.832] [vkEngine] [info] [FrameGraph Profile] task=ssao queue=0 gpu_task=0.173 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.040 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=ssao blur queue=0 gpu_task=0.153 ms pre_barrier=0.001 ms post_barrier=0.000 ms cpu_record=0.024 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=deferred lighting queue=0 gpu_task=0.212 ms pre_barrier=0.001 ms post_barrier=0.000 ms cpu_record=0.042 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=skybox render queue=0 gpu_task=0.014 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.046 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=atmosphere queue=0 gpu_task=0.282 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.038 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=transparent queue=0 gpu_task=0.015 ms pre_barrier=0.001 ms post_barrier=0.000 ms cpu_record=0.043 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=bloom queue=0 gpu_task=0.044 ms pre_barrier=0.001 ms post_barrier=0.000 ms cpu_record=0.021 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=tone mapping queue=0 gpu_task=0.012 ms pre_barrier=0.001 ms post_barrier=0.000 ms cpu_record=0.017 ms
[2026-07-22 01:48:01.833] [vkEngine] [info] [FrameGraph Profile] task=layered 2D render queue=0 gpu_task=0.004 ms pre_barrier=0.000 ms post_barrier=0.000 ms cpu_record=0.028 ms
```

让codex总结了下几帧的：
| Task              |     队列 |      GPU | CPU 录制 |
| ----------------- | -------: | -------: | -------: |
| gen sky ibl lut   |  Compute | 1.154 ms | 0.029 ms |
| atmosphere        | Graphics | 0.365 ms | 0.040 ms |
| ssao              | Graphics | 0.293 ms | 0.040 ms |
| deferred lighting | Graphics | 0.223 ms | 0.044 ms |
| ssao blur         | Graphics | 0.196 ms | 0.025 ms |
| gen sky lut       |  Compute | 0.113 ms | 0.030 ms |
| shadow pass       | Graphics | 0.082 ms | 0.289 ms |
| bloom             | Graphics | 0.044 ms | 0.023 ms |
| gbuffer pass      | Graphics | 0.033 ms | 0.096 ms |


有profile真的能很直接的看出很多问题

## d941012602666b3152298c81dcdc2847cd1a88b5 decal

关于TAA实现有一些遗留的问题
- 现在构造previousBuffer还是要全收集，如果一开始就有一个batch过程统一收集剔除后的model矩阵，替代现在的push constant上传流程，这样就不用每帧重新收集了，但是可能有同步问题
- 侵入到gbuffer pass和可能的其他部分，没有判断是否开启TAA
- 半透明的TAA


## 5002df1ecdd3e9bb4f0a96175652293bd44188ad camera manager

整个渲染系统要由现在的unit注册形式向直接使用scene manager 的 registry 的 ECS 系统方向重构

一些基本思路：
- DrawItem 包含渲染信息，比如pipeline, material, mesh，距离（深度），每个pass首先遍历对应的组件表，构建出batch
- 一个batch可以根据DrawItem类型构造，是DrawBatch<DrawItem>
- 提供一系列筛选/剔除器，比如视锥剔除函数在遍历的过程中判断是否要加入batch
- 一个batch里有一个draw item的列表，对应的内存事先开好或者动态伸缩并在不同帧之间预留，由pass持有这个batch并在不同帧之间复用空间
- 提供一种视图，与一个特定batch对应，是该batch中item的下标（为应对阴影剔除）
- 提供一系列排序器，可以在视图/batch上对应一个DrawItem来排序，比如根据(pipeline, material, mesh)元组排序，或者根据距离排序，DrawItem也可以定义默认的小于号重载，这样普通的排序就不需要排序器了
- 每个pass自行按需进行排序
- 一个单独的提交器针对一个给定的batch/视图提供渲染状态的基本维护（当前pipeline,当前描述符集, mesh等），并根据drawitem提供的信息组织提交并切换渲染状态
- 每个pass在自己的render函数里设定好pass的状态，然后调用batch进行渲染


这一轮改了以后还剩下几个需要解决的事情：
- TAA耦合还是比较严重
- 渲染资源回收时细粒度等待，现在WaitIdle粒度太粗了
- 实现实例化渲染
- 不同material可能共享相同的pipeline