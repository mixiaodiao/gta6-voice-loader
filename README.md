# GTA6 Voice — PS5 中文语音加载器

以 v0.9.4.4 实机测试版本为基础的维护交接项目。通过游戏的资源请求、加载和解码器绑定流程，将符合条件的原声音频替换为独立 `voice-full.pack` 中的素材。运行时不需要替换 RPF，也不修改已安装的 PKG。

**已测试组合：PS5 13.42、kstuff-ng-1.0、PPSA38500 用户提供的 002 补丁版本。** 13.x 是程序允许的范围，不代表全部 13.x 已测试。其他固件暂不支持。游戏版本也需与内置指针、代码签名匹配。

## 使用

1. 使用 `release/gta6-voice-request-full.elf`。这是用户最后实测的原始二进制，SHA-256：`99165483fe4096e7a03622dece54a98baa2505a089ae71e308190068c8740a49`。
2. 自行准备 pack，放在 USB 的 `GTA6_Voice/pack/story000/voice-full.pack`，或内置 `/data/gta-voice/GTA6_Voice/pack/story000/voice-full.pack`。
3. 重启主机，加载 kstuff，再加载语音 ELF。可以先运行 ELF，监测器会等待游戏启动。看到版本号并不等于接入完成；等待“语音拦截接入完成”后再重播要验证的对白。
4. 日志位于 `/data/gta-voice/voice-request-full.log`。更新 ELF 时先重启主机；不要叠加不同版本。

本项目不提供汉化素材、游戏文件、RPF、eboot、现成 pack 或解密密钥。pack 还保存了用于精确匹配的原声音频，因此它也不是纯索引文件。

## 编译与制作 pack

Windows x64，在项目目录运行：

```powershell
powershell -ExecutionPolicy Bypass -File .\install-deps.ps1
# 编辑 config.local.json，指定自己提供的 eboot、RPF 和 pack 路径
.\Make_Pack.cmd
.\Build.cmd
```

已有依赖可直接复制 `config.example.json` 为 `config.local.json` 并设置路径。安装脚本只写本目录的 `deps/`，不修改系统 PATH；依赖不随仓库分发。SDK 自动下载不可用时，可使用 `-SdkArchive X:\path\ps5-payload-sdk.zip`。

编译会执行启动、生命周期和真实 pack 的 worker 测试。需要提供匹配的 eboot 和已经制作好的 pack；输出在 `build/request/`。不要直接覆盖已实测的 release ELF。

- [编译和依赖](docs/BUILD.md)
- [pack 制作、更新素材](docs/PACK.md)
- [架构和维护入口](docs/MAINTENANCE.md)
- [固件兼容性](docs/COMPATIBILITY.md)
- [测试结果和已知限制](docs/STATUS.md)
- [来源与许可证](THIRD_PARTY_NOTICES.md)

## 当前效果

用户反馈 v0.9.4.4 整体可用。最近一次日志中，带非零资源选择器的 91 次绑定有 73 次成功替换；其余 18 次涉及的 12 个标识不在当前 pack 中。之前错过的 `1e2a188d` 已成功替换。这是特定日志的结果，不是全游戏覆盖率，也不代表 73 句独立对白。

部分 Xbox 中文包素材仍为英文，替换器不会生成缺失的中文。没有明确资源标识的未替换音频仍需分析，不能把所有英文都归为素材缺失。

本项目为非官方实验性工具，与游戏厂商无关联。维护时保留 GPL 及上游来源说明。

## 作者的话

这个项目最初只是想让自己在 PS5 上玩到中文配音。我负责提出需求、来回测试、听声音、发日志；**整个项目我一行代码也没写，代码和分析工作都是通过 OpenAI Astra 模型完成的。**

我比较懒，也不一定会把它一直折腾到完美版本。目前能用就先分享出来，肯定还有没覆盖到的场景和问题。欢迎大家自己尝试、提交问题、改代码，或者直接 fork 接着做。希望这些源码、日志经验和 pack 制作工具能让后来的人少走一点弯路。

我手上就一台 PS5，其他固件和游戏版本也没条件测试。欢迎大家把源码和文档交给自己常用的 AI，一起分析、调整、验证，再把实际结果分享回来；请保留版本校验，逐步确认适配效果。也期待以后出现更完整的中文语音库，让接手的朋友有机会做出覆盖更全面、更加接近理想效果的版本。

AI 生成并不代表代码天然正确；这里明确区分编译测试和实际主机测试，具体兼容范围以文档及实测结果为准。

## 致谢

感谢 [ZiZc3/VI-Patch](https://github.com/ZiZc3/VI-Patch) 提供的 PS5 游戏补丁实践与平台辅助实现参考；本项目的进程查询、页表访问部分基于相关参考代码改编。

感谢 [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) 和 [mstorsjo/llvm-mingw](https://github.com/mstorsjo/llvm-mingw) 提供开发与编译基础，也感谢 [xiph/opus](https://github.com/xiph/opus) 为音频验证提供解码库。

感谢 [rpfexplorer/ViceViewerVI](https://github.com/rpfexplorer/ViceViewerVI) 等档案分析项目，以及 forge9 的 AWC/RPF9 格式研究资料，为前期核对音频来源提供参考。

调研过程中还参考了 [bizkut/openleonidaloader](https://github.com/bizkut/openleonidaloader) 所展示的游戏内扩展方向；它是技术思路参考，并非本加载器的运行依赖，也不表示本项目继承了它的全部功能。

特别感谢 **bilibili UP 主「绪留白」制作的中文配音文件**，让这次 PS5 中文配音尝试有了素材基础。也感谢愿意协助测试和继续维护的朋友。

音频素材由使用者自行准备，本仓库不分发。致谢不代表素材作者或上述项目为本项目的实现、效果、兼容性背书，也不表示本仓库取得了音频再分发授权。更具体的来源与许可证说明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
