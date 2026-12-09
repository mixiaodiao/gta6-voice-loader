# 构建说明

## 依赖

Windows x64、Node.js、LLVM-MinGW、PS5 Payload SDK Windows 版；制作 pack 另外需要 Opus 1.5.2 源码。Windows 自带 tar 用于安装脚本解压。依赖均在用户机器下载，不包含在项目压缩包。

`install-deps.ps1 -PlanOnly` 只显示计划。实际安装下载 Node 22.16.0、LLVM-MinGW 20261202、SDK v0.50 发布包和 Opus 1.5.2。安装后记录下载 URL、SHA-256 以及是否与发布方预期校验值比较。不要把“已计算 SHA-256”误认为经过独立签名认证。

如网络/证书/代理失败，不会关闭 TLS 校验。可自行从官方项目下载依赖，解压并配置路径。SDK 上游更新可能影响输出；实测发行 ELF 保持不变，接手者需对新编译的 ELF 再做主机测试。

## 配置

`config.local.json` 不提交版本库。所有相对路径相对于项目根目录；命令从项目目录运行。也可通过环境变量 `VOICE_CONFIG` 指向另一份配置。

| 配置项 | 含义 |
| --- | --- |
| compilerBin | 包含 clang.exe、clang-23.exe、llvm-ar.exe、ld.lld.exe 的目录 |
| sdk | 包含 target/include、target/lib、win 的 SDK 根目录 |
| opusSource | Opus 源码根目录 |
| opusBuildRoot | Opus 输出前缀，静态库位于其 build/opus-host/libopus.a |
| buildDir | 编译产物和中间文件目录 |
| eboot | 用户提供的、匹配既有版本的 eboot-patched.bin |
| originalRpf / mandarinRpf | 原版 PS5 和中文 Xbox 源档案 |
| plan | 经验证的 AWC 位置和 SHA-256 映射 |
| pack | 编译时真实 worker 测试读取的已完成 pack |
| packOutput | 新 pack 输出路径；已有文件时拒绝覆盖 |

`build-request-voice.cjs` 检查 eboot SHA-256：`206faf4327bb1f6bb7ecbe4ca7f2285711ff17bdbedc42407319b6da1890df51`。不匹配时必须重新研究版本，不能仅删掉断言。

构建步骤：编译启动测试 → 编译并检查代码空间大小 → 验证游戏配置及指针关系 → 生命周期测试 → full worker 实源测试 → 链接并修正 ELF 动态节头 → 生成 SHA-256 和构建报告。

交接版默认只构建 full。small 需要此前特定场景的内嵌音频头，未随公开仓库分发；不要直接打开 VR_SMALL 后期待可以独立编译。历史 probe 文件仅用于提取平台辅助代码，不作为旧版程序的完整构建目标。
