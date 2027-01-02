# 1.13 resource migration (legacy-compatible patch)

This patch updates the 0.6.1 terrain atlas using the original legacy tile UV indices and replaces compatible mob skins whose UV dimensions match the old renderer. Unsupported slots are preserved from the original atlas.

## Audio compatibility

The supplied 1.13 audio files are FSB5 sample banks. The Android 0.6.1 build currently compiles audio as raw PCM arrays included by `src/client/sound/Sound.cpp`; its OpenSL ES path does not load FSB5. Therefore this patch deliberately does not overwrite the old PCM files with incompatible data. A proper audio migration requires an FSB5 decoder/transcoder step and a runtime resource-loading change, followed by NDK and in-game validation.

## Integration

Copy the contents of `files/` over the repository root (the existing `apply.yml` workflow does this).

## 合并时的修正

以下格子按 0.6.1 的图集编号修正（覆盖上面报告中的对应条目）：3 草方块侧面、56、95 小麦成熟阶段恢复原图；16 改用 cobblestone，50 改用 diamond_ore，224 改用 nether_brick。
另外 gui/items.png 有 68 个轮廓一致的图标更新为 1.13 版本。
