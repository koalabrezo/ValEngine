# ValEngine 简体中文汉化

面向上游 [koalabrezo/ValEngine](https://github.com/koalabrezo/ValEngine) 的非官方简体中文汉化。全部在源码层实现：外置 UTF-8 词典、英文回退、开源中文字体与 HUD 的 UTF-8 排版修正，不使用屏幕覆盖、OCR 或注入。

当前 PR 分支已移植到上游 `v1.16.01`（`5cbcdc1`），保留上游的设置导入、VSync、新按键与详细初始化错误，并为新增界面补齐中文。完整技术说明、覆盖范围、验证结果和已知边界见 [汉化说明.md](汉化说明.md)，实机截图见 [docs/localization](docs/localization)。

## 语言与回退

- 简体中文 Windows 自动选择 `zh-CN`，其他系统回退 `en-US`。
- “设置 → 通用 → 语言”可选跟随 Windows、简体中文或 English；也支持 `VAL_LANG=zh-CN` / `VAL_LANG=en-US`。
- 中文缺失词条逐条回退英文；语法或占位符错误只影响该条；整个中文 JSON 损坏时回退完整英文并写诊断日志。英文界面保持原有交互与外观。
- 界面显示语言只改变展示文本，不修改资源文件名、配置键、训练/谱面格式或控件稳定 ID。

## 构建

需要 Windows、Visual Studio C++ x64 与 CMake；构建主程序不依赖 .NET SDK。Linux 驱动提取器的构建仍遵循上游 README。

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
python -X utf8 tools/i18n/check.py resources/lang
```

CMake 会把 `resources/` 复制到 `build/Release/resources/`。发布时保持可执行文件同级的 `resources/lang` 与 `resources/fonts` 即可。`tools/dev.ps1 package` 已同步复制这些资源。

## 词库与参与翻译

- `resources/lang/en-US.json` 与 `zh-CN.json` 当前共 882 条：774 条静态文案、108 条命名占位符模板。
- 普通静态标签以英文原文作为 key，润色中文只需修改 `zh-CN.json`；带 `{name}` 的句子须在中英文同时保留同名占位符。
- 中文使用 Noto Sans SC Regular / Medium / Bold / Black / Light（约 42 MB），按 SIL OFL 1.1 分发。后续可在不损害缺字回退的前提下评估字体子集化或只保留必要字重，以减小仓库与下载体积。
- 游戏提取的皮肤专名、玩家自建名称与深层读取器日志属于数据或诊断，不进入固定界面词条。

## 许可与来源

- ValEngine 原项目及修改版按 GNU GPL v3.0 分发，保留 [LICENSE](LICENSE) 与上游版权信息。
- Noto Sans SC 按 SIL Open Font License 1.1 分发，见 `resources/fonts/OFL.txt` 与 [THIRD_PARTY.md](THIRD_PARTY.md)。
- 模型、贴图、声音、游戏素材及商标属于 Riot Games。本仓库只包含源码、项目界面文本与开源字体，不包含游戏提取资源、游戏字体、密钥、映射或个人配置。
- 本汉化为粉丝作品，不代表 Riot Games、ValEngine 作者或被其认可。
