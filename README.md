# GTA6 Voice — PS5 中文语音加载器

当前源码：**v0.9.26.1214.2**。通过游戏资源加载与解码流程，从独立 pack 读取中文语音；运行时不需要替换 RPF 或修改已安装 PKG。新增警讯/主角/其他角色开关，默认全部开启。

游戏：PPSA38500、对应 002 补丁。固件实验性适配 4.00–13.60 中明确列出的 47 个版本，详见 [兼容性](docs/COMPATIBILITY.md)。仅 13.42 的前序版本有实机记录，新版尚未实测；代码签名和 SDK 内核配置仍须匹配。

## 使用

1. 使用 [gta6-voice-0.9.26.1214.2.elf](release/gta6-voice-0.9.26.1214.2.elf)。旧版 ELF 留作历史记录。
2. 将自己准备的 `voice-full.pack` 和配套 `voice-full.pack.categories` 放在同一目录：USB 根目录 `GTA6_Voice/pack/story000/`，或内置 `/data/gta-voice/`。
3. 重启主机，按原有方式开启 kstuff，再加载 ELF；可以先开 ELF 再启动游戏。等待“中文语音已启用”。缺包会提示路径，正常版不写文件日志。
4. 配置文件是 `/data/gta-voice/config.ini`。缺失时自动生成全开配置，已有文件不覆盖。换配置后重启再加载。

只开警讯：

```ini
police=1
main=0
others=0
```

`police` 为调度/直升机等警讯（包括手柄）；`main` 为 Jason、Lucia；`others` 为其他人物对白。1 开启中文、0 保留原声。全部开启可以不带分类文件；选择部分类型必须带与 pack 匹配的分类文件。详见 [配置说明](docs/CONFIGURATION.md)。

## 当前素材进度

2026-12-14 本地测试包：人物资源 157,615 条（主角 76,007、其他 81,608），警讯映射 1,022,811 条，复用 307 条通用中文播报。数量是资源条目，不是互不重复的完整台词；警讯概括警方行动，覆盖率不等于实际播放替换率。

转换已暂停，基础语音库尚余约 41.4 万条资源暂不继续制作，其中含无明确台词和非语言发声。这不是完整游戏汉化，未覆盖内容保留原声。

**本仓库不提供游戏、RPF、eboot、原声、配音、pack、解密密钥或 API 凭据。** VNF2 不保存原声负载，但包含用户自行准备的替换音频，也不随源码发布。

## 构建和维护

Windows x64：运行 `install-deps.ps1` 安装依赖，编辑 `config.local.json`，指定自己的匹配 eboot 后运行 `Build.cmd`。依赖不随仓库打包。构建执行固件、配置、AWC、生命周期、VNF1/VNF2 worker 测试，使用合成测试数据，不需要用户的语音包。输出位于配置的 buildDir。

- [编译](docs/BUILD.md) · [pack 与分类制作](docs/PACK.md)
- [维护入口](docs/MAINTENANCE.md) · [兼容性](docs/COMPATIBILITY.md)
- [测试与限制](docs/STATUS.md) · [更新记录](CHANGELOG.md)
- [来源与许可证](THIRD_PARTY_NOTICES.md) · [文字版说明](docs/说明.txt)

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


后续的 PS5 台词/语音关联研究还参考了 holdmysocks/SixNG，警讯分类调研参考了 yiiyaahaa/fishsub；它们不是 ELF 的运行依赖。仓库只发布自己的代码和文档，不附带这些项目的字幕/音频数据库。
