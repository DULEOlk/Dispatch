# 派遣桌面源图

当前卷宗 Widget 使用三层独立纹理，源 PNG 在此保留，便于后续修改和跨机器重导：

| 源图 | UE Texture | 用途 |
|---|---|---|
| `DeskWood_20260930.png` | `ChatGPT_图像_2026年9月30日_15_33_25` | 连续木桌底图，2083×755 |
| `DeskDecor_Left_20260930.png` | `ChatGPT_图像_2026年9月30日_15_36_34` | 左侧透明装饰，724×2172 |
| `DeskDecor_Right_20260930.png` | `ChatGPT_图像_2026年9月30日_15_36_42` | 右侧透明装饰，724×2172 |

这些源图是用户已在 UE 中摆好并测试的版本。当前 Texture 的导入路径仍可能指向用户的 Downloads；需要重导时请明确选择这里对应的源图，不要把三层重新合并成一张背景。

旧 Pan/DarkDecor 合成桌面试验版已从 `Content` 移至本机 `Saved/CodexBackups/CommissionMaterialCleanup_20260930/`，不属于当前运行画刷。
