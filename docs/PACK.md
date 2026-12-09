# pack 制作与更新

## 重建既有来源

设置 `originalRpf`、`mandarinRpf`、`plan`、`packOutput`，运行 `Make_Pack.cmd`。

1. 从 Opus 源码构建 host 静态库。
2. 对映射中的每一对 AWC 验证偏移、长度、ADAT 标记和 SHA-256。旧映射不匹配即停止。
3. 生成 sources.tsv，并编译、运行 `voice-full-convert.c`。
4. 转换器按 AWC stream ID 对应，跳过未变化音频；校验格式、原声 seek 表及中文 Opus 解码，写入临时 pack。
5. `finalize-full-pack.cjs` 补充新 seek 表校验值，去掉重复项，排除相同原声映射到不同替换内容的歧义项，更新索引 CRC 和 manifest。
6. 成功后将 `.partial` 改名为最终 pack。失败保留中间产物；修复后使用新的输出名，不要把 partial 放到主机。

`conversion.jsonl` 包含接受/排除原因，`Full_Pack_Summary.json` 和 `.manifest.json` 包含最终条数和哈希。原脚本中的历史固定数量已从通用 finalize 脚本删除。

## 新版中文素材

`profiles/source-plan.json` 仅对应已有来源的 53364 对 AWC；64 个缺少可识别 ADAT 的旧资源未包含。它不是适用于任意 RPF 的目录表，也不是每个人物/字幕的清单。

RPF 发生移动、重打包或音频更新时，先用支持该来源版本的 RPF 分析工具导出两个 JSON 数组。每个 AWC 项至少包括：

```json
[
  {
    "groupHash": "16位十六进制组标识",
    "nameHash": "16位十六进制文件标识",
    "absoluteOffset": 123456,
    "size": 32768,
    "sha256": "对应AWC全部字节的64位十六进制SHA256",
    "hasAwcMagic": true
  }
]
```

偏移必须指向配置 RPF 中可以直接读取的 ADAT 字节。若档案中的音频仍加密/压缩，不能把密文位置作为这里的偏移；需先生成可读来源并针对它重新导出清单。本项目不自动解密 RPF，也不分发密钥。

```powershell
node make-plan.cjs original-inventory.json mandarin-inventory.json new-plan.json
```

它按 groupHash + nameHash 配对，拒绝重复身份，跳过整个未变化 AWC。更新配置里的 plan，再运行制作。转换器会继续逐条校验 stream、格式和解码数据。首次验证新来源建议另建一份只包含少量 accepted 项的 plan 和独立输出路径，再制作完整包。

## 格式与边界

VNF1 v1，头部保留 16384 字节，音频按 2048 字节对齐，索引每项 80 字节。布局定义见 `voice-full-format.h`，校验规则见 `voice-full-pack.h`。

每项保存原声音频/seek 表、新音频/seek 表、stream ID、原版 samples，以及哈希。运行时按 stream 找候选，再核对原声参数及实际字节；不能只凭一个 ID 强制替换。

当前转换器只接受匹配的单声道 Opus 音频及特定 AWC 参数，检查 48kHz 下每个包 960 samples，重建中文 A3 seek 表。它不提供任意 WAV/MP3 转 AWC、重采样或 TTS 功能；通常是提取和校验已有 Opus 字节，而非重新编码。格式变化、时长/循环不符合、中文帧数不足等会排除。

代码目前保留原版声明时长和整句选择语义。长配音可能受到游戏原始对白时间范围限制；不要承诺任意时长都会完整播放。包内条数变化通常不需要重编 ELF，但格式/游戏布局变化可能需要。
