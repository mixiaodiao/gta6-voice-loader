# 编译 v0.9.26.1214.2

沿用根目录 install-deps.ps1：依赖安装到 deps，不修改系统 PATH。使用已有依赖时，复制 config.example.json 为 config.local.json，设置 compilerBin、sdk、eboot、buildDir；私有配置不可提交。

本次使用 PS5 payload SDK v0.50 与 LLVM-MinGW 20261202。SDK 不随仓库分发；构建不同 SDK 后应检查固件初始化与 pmap 偏移，不可仅修改版本白名单。

运行 Build.cmd，或在根目录执行 node build-request-voice.cjs。需要你自己提供与 profiles 对应的 eboot；脚本验证其 SHA256，再提取签名。不会上传或复制该文件进源码目录。

公开构建只生成 full 版本，不依赖早期内嵌场景音频。VNF1/VNF2 测试夹具由 make-v2-fixture.cjs 自动生成；配置测试验证全部八种开关组合、错误值、分类文件缺失/不匹配等。构建输出和夹具位于 buildDir（配置测试的短暂文件位于当前目录，测试结束移除）。

最新 ELF 在 release/gta6-voice-0.9.26.1214.2.elf。旧 release/gta6-voice-request-full.elf 仍是 0.9.4.4 历史实测二进制。不要把“已编译”当作“已实机验证”。
