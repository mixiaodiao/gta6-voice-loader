# 当前维护入口（0.9.26.1214.2）

- voice-user-config.h：三个开关的严格解析；默认文件创建在 main。
- voice-category-filter.h：VCT1 校验与索引筛选。
- voice-request-firmware.h：显式固件配置及 pmap 偏移预期。
- voice-awc-layout.h：警讯等大头部布局，保留大小和边界限制。
- voice-full-format.h / voice-request-worker.h：VNF2 指纹、共享音频与替换采样数。
- voice-request-main.c：游戏监测、签名检查、启动、中文通知。
- make-categories.cjs：从完整资源身份映射生成分类文件。

当前 release 关闭文件日志与绑定追踪存储；保持解码器的整句语言选择与生命周期释放。以下原说明描述旧版维护背景，其中日志设置以当前源码为准：

## 历史：架构与维护入口

`voice-request-main.c` 监测 PPSA38500、等待主模块与音频池，验证既有函数指针/签名及空白代码空间，安装回调。最先安装可提供分配服务的回调，收到确认后才启用替换。

`voice-request-hook.c` 运行在游戏进程：登记请求与已驻留资源，处理资源状态、解码器绑定、重置和销毁。回调不读磁盘、不等待 worker。它通过命令队列在游戏线程执行分配/发布等操作。

`voice-request-worker.h` 运行在 ELF 侧：读取 pack 索引、解析原始 AWC、准备候选、上传和请求发布。v0.9.4.4 每轮优先处理资源再处理日志；整池分批扫描，优先已知选择器，定期按最早请求顺序处理以保持公平。

`voice-request-shared.h` 定义跨进程布局、状态和日志结构。WAIT→READY/ORIGINAL；generation 防止旧任务发布到已复用槽。已选语言按解码器保持，避免一句话中英混播。已引用中文缓冲区在相关资源/解码器生命周期结束后释放，不是无限预加载整个包。

`voice-request-log.h` 缓冲诊断，关键通知即时刷新。诊断 ring 为 256 条，每轮最多消费 64 条，每游戏会话最多记录 250000 条；达到上限只影响诊断。异常断电可能丢失尚未刷新的尾部。

## 调试

- REQUEST_HEADER / CANDIDATE：发现的资源候选，不证明最终发声。
- REQUEST_READY：准备并发布完毕；elapsed_ms 是准备耗时，不是精确播放延迟。
- REQUEST_BIND_TRACE：真正的解码器绑定；matched=1/reason=0 表示该次已换成新数据，仍不能单独推导字幕或扬声器输出。
- stage=1/node=0：绑定时仍无已发布候选，可能是准备时机问题。
- no_pack_stream：解析出的资源在包中无候选；不能直接断定全来源都没有中文。
- reason=1 等比较失败：查看当次资源、generation、候选参数；不要全局放宽校验。
- STATS：检查 timeout/stale/decoder_overflow/retire_deferred 和内存回收。

`node voice-log-review.cjs log文件 pack文件 输出目录` 生成离线试听网页。网页播放的是包内素材，不是 PS5 录音，候选不是已确认的听到台词。字幕→语音→人物的完整映射尚未建立。

## 修改后验证

运行 Build.cmd；再用目标固件和游戏版本验证进入游戏、重复对白、场景切换、回收和退出。保持原版基线并使用不同版本号。没有主机测试时只能标注编译/host 测试通过。

不要将历史 ShellCore 整包重定向路径混入本架构；早期方案曾导致崩溃。此次公开内容围绕最后可用的 request/worker/pack 路径整理。

