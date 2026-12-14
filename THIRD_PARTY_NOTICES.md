# 来源与许可证

当前 request 代码及平台辅助代码保留 GPL-3.0-or-later 标记，本仓库按该许可证交接，全文见 LICENSE。未为来源不明的外部游戏/素材赋予再分发许可。

- 平台进程查询、页表访问辅助实现由已有本地 VI-Patch 参考代码改编。来源：https://github.com/ZiZc3/VI-Patch 。保留源文件内的署名说明。此次交接并未附带 VI-Patch 的完整图形/菜单/电台功能。
- PS5 Payload SDK：https://github.com/ps5-payload-dev/sdk 。本项目链接其库；依赖自行下载，保留 SDK 随附许可证与版权说明。
- LLVM-MinGW：https://github.com/mstorsjo/llvm-mingw 。仅为编译依赖，不随项目分发。
- Opus 1.5.2：https://opus-codec.org/ 。pack 制作工具使用 host 解码库验证音频；依赖源码下载后应保留其 COPYING。
- Node.js：https://nodejs.org/ 。运行构建脚本及离线分析，不随项目分发。
- RPF 调研参考了 https://github.com/rpfexplorer/ViceViewerVI 的档案与 eboot 读取实现，以及本地保存的 forge9 AWC/RPF9 格式资料。这些调研工具、密钥数据和游戏内容没有打入本仓库。
- https://github.com/bizkut/openleonidaloader 是用户提出的游戏内扩展思路参考；不属于本加载器的运行依赖。

仓库不包含游戏 eboot、音频、RPF、完整 pack、提取的解密密钥或账号凭据。profiles 中仅保留既有版本布局及映射元数据；使用者自行提供来源文件。release ELF 是 full 版加载程序，不内嵌此前 small 版测试音频。

特别感谢 bilibili UP 主「绪留白」制作的中文配音文件。音频素材不包含在本仓库中，请自行取得并遵守原作者说明；此处致谢不构成素材再分发授权。

## 后续资料参考

PS5 语音/字幕关联研究参考 holdmysocks/SixNG；警讯分类调研参考 yiiyaahaa/fishsub。它们不是 ELF 运行依赖，仓库不分发其字幕或音频数据库。原有许可证及上游声明继续保留。
