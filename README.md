# Samsara LSP

Android LSPosed 菜单模块，提供 **Opai / Modern / Neverlose** 三套界面、独立 HUD、主题快捷开关与自动配置保存。

> **二次开发说明（Attribution）**
>
> 本项目并非原创，而是基于原作者 **wanmian**（GitHub: [@wanmian0323](https://github.com/wanmian0323)）的 [Samsara-LSP](https://github.com/wanmian0323/Samsara-LSP) 源码所做的二次修改 / 7.3 适配版本，沿用原项目 **GNU AGPLv3** 许可证公开。原项目的版权归原作者所有；本仓库只是其源码的修改版，并保留了原始 LICENSE、LICENSES 与 NOTICE。部分游戏功能实现改编自用户提供的 ModGlass 2.2.95 源码（详见 NOTICE）。
>
> 本版本主要改动：适配原神国服 7.3（`libyuanshen.so` MD5 `e79b90d1ac0cd8725c851321a591c38e`，Build ID `4747e8f0e2caf1134bc77e435e18a0580ca09b51`），并支持国服包名 `com.miHoYo.Yuanshen` 与 `com.miHoYo.Yuanshen.xiyu`；补全双光环伤害事件路径（含 ×5 折算补偿、伤害上限提高到 2147483647）、7.3 实体发光 / 披风、简化版静默拾取 / 静默锚点（传送+交互）等。
>
> **当前仅适配上述 MD5 的 ARM64 国服 7.3 游戏库**，其它版本/地区/渠道的 libyuanshen.so 未验证，可能无效。自定义天空（Custom Sky）在 7.3 上仍不可用（旧适配库为 7.2 专用预编译库）。静默拾取/锚点为简化实现，详见正文。

本地 `0730.4` 适配国服 7.3（Build ID `4747e8f0e2caf1134bc77e435e18a0580ca09b51`；游戏库 `libyuanshen.so` MD5 `e79b90d1ac0cd8725c851321a591c38e`）：在绘制、队伍、自由移动和显示功能之外，包含双光环、攻击元素、怪物阵营、附近拾取/开箱、剧情跳过/镜头、本地切人检查、实体生成（重复/循环/布局文件/3D 位置编辑）、实体发光（Entity Glow）、披风（Cape）以及简化版静默拾取/静默锚点（传送到目标后交互）。支持 `com.miHoYo.Yuanshen` 与 `com.miHoYo.Yuanshen.xiyu` 两个包名。自定义天空（Custom Sky）在 7.3 上保持停用（旧适配器为 7.2 专用的预编译二进制，没有源码）；静默拾取/锚点不是 7.2 原版的封包静默/全图解锁实现，仅对当前已加载的实体生效。旧版适配、三套界面和配置保留。

## 界面预览

早期演示截图，仅展示界面风格。

| Opai | Modern | Neverlose |
| :---: | :---: | :---: |
| [![Opai 界面](docs/opai.png)](docs/opai.png) | [![Modern 界面](docs/modern.png)](docs/modern.png) | [![Neverlose 界面](docs/neverlose.png)](docs/neverlose.png) |

## 使用

1. 安装 APK，在 LSPosed 中启用，作用域选择 `com.miHoYo.Yuanshen`（xiyu 版同时支持 `com.miHoYo.Yuanshen.xiyu`），重启游戏。纯模块，无桌面图标或应用页面。
2. **音量加打开菜单，音量减收起菜单**，正常调音量功能保留；HUD 独立显示。
3. 在「杂项 / 其他 → 界面设置」切换风格和调整缩放。长按功能可启用「快速开关」，收起菜单后点击控制、拖动定位。
4. 界面设置中的实验性「防录屏」尝试排除模块渲染图层，依赖系统支持，详见 [对接说明](docs/CAPTURE.md)。
5. 辅助（Player）→ 实体生成：点「选择布局文件」打开系统文件管理器，选择 JSON 后导入游戏私有目录，再点「加载布局并生成」。格式为 `{"configid":73046005,"entities":[{"x":0,"y":0,"z":0}]}`；以开始执行时的角色位置为固定原点，按 XYZ 偏移在一次游戏线程执行中集中提交。普通物体可重复点击「生成一次」，布局完成后可再次生成，不设生成总数、文件大小或布局点数的固定上限。保留停止生成和清理；集中创建期间菜单停止命令需等游戏线程恢复处理。自动尝试联机创建通知，无独立开关；队友可见性待验证，怪物同步入口尚未核对。
   内置「中华人民共和国 万岁」664 点布局，物件 ID `73046005`，点击「生成内置布局」即可重复生成，无需选择文件。
6. 实体生成中开启「3D位置编辑器」，预览内置或选中的布局。收起菜单后拖动红 X、绿 Y、蓝 Z 轴端，或在菜单调整 XYZ、朝向和布局缩放；「原点移到角色」重新定位，「按预览位置生成」使用相同变换创建。预览不改变已有物体。
7. 两套光环支持自定义频率输入（0.001–1000 Hz，留空使用滑块），实际受游戏回调频率限制。「同时目标数」默认 0，表示范围内全部有效怪物；可填写数量筛选。原有 8/30 目标及每轮 8 次调用限制已移除，目标 HUD 仍最多显示三框。

切人选项仅处理本地检查，服务器仍可能拒绝冷却中的请求；保留真实倒计时并记录响应结果。除雾现同时处理 CloudRenderer、两版按高度切换的云层网格及局部体积雾，关闭后恢复。粒子清理和原有绘制、自由移动保留；实际云海覆盖仍待游戏内复测。

默认 English、冷启动 Opai；语言在界面设置中切换，配置自动保存。APK 无独立字体文件。本地 0721.8 Release（内部版本码 730）提供网易云播放器与独立音乐 HUD（封面、进度、切歌、同步歌词），视觉分类新增 UID 隐藏／自定义文字、广角 30–120、显示派蒙；光环目标最多三框并自动轮换，水印外观固定，仅随防录屏开关自动显隐；原神登录页提供扫码与加密存号，杂项可管理账号；保留五个分类和已接入的功能控件；仅适配已核对的 ARM64 国服构建，游戏效果待真机验证。天空适配库仅支持 4KB 内存页，详见 [说明](docs/USAGE.md)。

## 构建

JDK 17（实测 JDK 21 亦可）、SDK 36、NDK 27.0.12077973、CMake 3.22.1；Release 签名在本地 `.signing/release.properties` 配置，私钥不随源码分发（本仓库不含任何密钥/签名文件）。

```bash
./gradlew :lsp:assembleDebug
# 测试源码编译/主机回归（tests/ 下为纯主机测试）
cmake -S tests -B /tmp/samsara-tests -G "Unix Makefiles" && cmake --build /tmp/samsara-tests -j4
```

详见 [使用与开发说明](docs/USAGE.md)。

## 上游与致谢

- 原始项目：**Samsara LSP**，作者 **wanmian**（wanmian0323），<https://github.com/wanmian0323/Samsara-LSP>（AGPLv3）。本仓库是在其源码上的 7.3 二次修改版。
- 部分游戏功能实现源自用户提供的 **ModGlass 2.2.95** 提取与本地源码树（见 NOTICE）；原始项目版权归其作者所有。
- 参考项目：Columbina（wanmian0323）、DangoMusic（Sorihiko）等，详见 NOTICE 与 docs/USAGE.md。
- 第三方组件（Dear ImGui、Dobby、libxposed API、ZXing、字体等）保留各自许可证，见 NOTICE 与 LICENSES/。

## 许可

[GNU AGPLv3](LICENSE)。分发本项目及修改版须按协议提供相应源码；通过网络向用户提供修改版服务时也须按协议提供源码。私人使用不要求公开。

原始源码包随附的 GPLv3 代码保留原许可，文本见 [LICENSES/GPL-3.0.txt](LICENSES/GPL-3.0.txt)；与 AGPLv3 修改部分组合发布时适用 GPLv3 第 13 条。第三方组件保留各自许可，见 [NOTICE](NOTICE)。
