# Samsara LSP 3.6

新版 libxposed 模块，作用域支持 com.miHoYo.Yuanshen 与 com.miHoYo.Yuanshen.xiyu（主进程同名）。包名 dev.samsara.lsp，versionCode 9。minSdk 30，适配目标 Android 11–17；未完成所有系统、ROM、框架组合实测。minApiVersion 101、targetApiVersion 102。arm64-v8a / x86_64，GLES3。交付 APK 为调试签名测试包。

## 安装

覆盖安装 Samsara-LSP-3.6.apk，在 LSP 中启用 Samsara LSP，作用域勾选目标应用，完全结束并重启目标应用。模块桌面信息页提供本地预览；本地预览不等同游戏注入测试。

## 菜单与 HUD

音量加展开菜单，音量减收起菜单，两个键继续正常调节音量。长按不反复触发菜单开关。保留开、关动画。HUD 按各自开关持续显示，不随音量减关闭；编辑 HUD 时按音量减退出编辑。

## 风格与大小

没有独立的底部风格选择条，也没有顶部工具栏。

- Opai：在「杂项」里长按「界面设置」，展开详情。
- Modern：在「其他 / Other」找到「界面设置」，长按打开设置窗口。
- Neverlose：进入「杂项 / Misc」，找到「界面设置」项目；如已折叠，点标题展开。
- 在上述设置中，「界面风格」选择 Opai / Modern / Neverlose，「界面缩放」调节菜单大小（0.5–1.5，放大受屏幕可用空间限制）。

默认缩放同时参考屏幕像素、窗口尺寸及屏幕密度。手机和平板按各自屏幕适配；游戏横屏和测试软件竖屏的可用空间不同，可使用设置中的缩放进一步调整。改变布局尺寸后，UI 会限制在可见范围。

## 自动保存

没有手动保存按钮。功能开启/关闭、设置、界面风格和缩放、Opai 面板位置、Modern / Neverlose 主窗口位置、HUD 位置及快捷开关的位置自动保存。

修改后短间隔检查保存，切到后台时再次保存；快捷开关点击、拖动结束时立即保存。未发生操作时不持续写入。配置先写临时文件，再原子替换正式文件；键使用稳定功能/设置名称。老版本布局数据按兼容格式导入。

配置位于当前宿主私有 files/samsara-ui-v3/configuration-v1.txt，内部格式版本为 2。测试软件与游戏各自使用各自的私有配置。卸载或清除宿主数据会移除配置。

## 快速开关

长按任一功能打开其设置，在末尾启用「快速开关」。收起主菜单且关闭动画结束后，对应功能的小开关出现在屏幕上：

- 点击切换对应功能，不展开主菜单。
- 拖动调整位置，拖动不会同时切换功能。
- 开启或关闭状态用当前主题的颜色和滑块显示，样式随 Opai / Modern / Neverlose 改变。
- 大小约 72dp × 26dp，不随主菜单缩放一起变大；文字超出紧凑区域时裁切。
- 位置以 dp 保存，调整主菜单缩放不会改变快捷开关的屏幕位置。
- 主菜单展开时隐藏快捷开关，避免与菜单输入冲突；禁用该功能的「快速开关」后移除。
- 仅快捷开关区域接收它的点击/拖动；其它屏幕区域继续接收宿主触摸。

除3.8新增的 Entity Drawing 实体读取绘制外，其它原项目功能开关仍保留演示逻辑。

## 构建

JDK 17、SDK 36、NDK 27.0.12077973、CMake 3.22.1，设置 ANDROID_HOME：

    .\gradlew.bat :lsp:assembleDebug :lsp:lintDebug
    cmake -S tests -B build/check -G "MinGW Makefiles"
    cmake --build build/check -j 4
    ctest --test-dir build/check --output-on-failure

APK 输出在 lsp/build/outputs/apk/debug。源码不包含本地 SDK、缓存或签名私钥。模块框架入口为 META-INF/xposed/java_init.list；框架日志关键字 Samsara。保留 3.1 的上下文时钟/字体断言修复和 3.2 的 HUD 与菜单动画分离。

libxposed 官方参考：https://github.com/libxposed/example ，https://libxposed.github.io/api/io/github/libxposed/api/package-summary.html 。许可见 LICENSE 与各第三方目录。

## 3.5 实验性防录屏

界面设置新增默认关闭的防录屏开关，自动保存。具体作用范围、失败提示和设备验收步骤见 [防录屏对接说明](CAPTURE.md)。新增字形已补入中文字体子集；需要重建该子集时使用 tests/UpdateCaptureFont.py，输入 Google Fonts 官方 Noto Sans SC 可变字体。

## 3.6 语言、启动与字体

- 语言选项已移入杂项/其他 → Interface Settings（界面设置）→ Language，提供 English / 中文，默认 English；显式选择后的语言随配置保存。原三个页面上的独立语言按钮已移除。
- 每次进程冷启动从 Opai 开始；其它功能状态、设置和位置仍恢复。运行中可继续切换 Modern / Neverlose。
- 字体源文件位于 menu/src/main/fonts，CMake 使用 EmbeddedFonts.cmake 将原始字节编入各 ABI 原生库的只读段。APK 不含独立 .ttf/.otf/.ttc/.woff 文件，也不向共享存储导出字体。
- APK 中保留 assets/licenses 下的字体许可文本。源码包保留原始字体，供可复现构建使用；字体不是加密或不可提取的数据。
- samsara-v33.xml 等旧文件来自之前 ADB 的界面转储，不是模块运行时生成的文件。新版不写共享存储 XML，配置仍存宿主应用私有目录。

## 3.7 水印

其他/杂项新增 Watermark（水印），默认开启。文字固定为「zako 不售卖 卖的均为圈钱」，半透明错列平铺，以交替倾斜方向连续移动。长按该项可调透明度、字号和速度，自动保存。水印不随音量键隐藏菜单；关闭 Watermark 可隐藏，且不接收触摸。防录屏作用于同一 UI 表面，也包含水印。灵动岛品牌文字改为 zako，Opai 主题名称保留。此版本仅本地交付。

## 3.8 实体绘制

Visual → Entity Drawing 新增真实游戏实体标签、连线和顶部统计；长按可设置并自动保存。当前仅支持指定国服 ARM64 游戏构建，版本边界和自测步骤见 [实体绘制说明](ENTITY-DRAWING.md)。本次未进行真机注入验收。

## 3.9 灵动岛与披风

源码工作目录为 E:/genshen。灵动岛保存独立的水平中心与顶部距离，实体数量、通知和其它控件不会修改其锚点；灵动岛在所有菜单、水印和实体标签之后绘制。通知改为右上角独立显示。实体统计仍避开灵动岛。

Visual → Cape（披风）现在会为受支持国服 ARM64 构建中的当前角色创建背部场景装饰。十二段网格跟随角色根 Transform，提供四组程序化配色、长度、宽度和摆动；它不是滑翔翼，不改变移动或战斗属性。新增物件的碰撞体会立即移除。关闭开关、切换角色时清理创建的物件、独立材质与 GC 句柄，切换后重新附着。模型按正常场景深度绘制，不是屏幕贴图；长度和背部高度可能需要适配不同体型。游戏版本仍限定6d85e314…，其它版本不会创建模型。

本次只做了构建、配置和灵动岛回归验证，披风创建、原生 ABI、遮挡、材质与角色体型适配尚待真机验收。若创建失败，请查看 SamsaraCape 日志。未上传 GitHub。

## 3.10 原神 HUD

HUD 背包替换为当前队伍四个角色头像，保持队伍 GUID 列表顺序并高亮当前角色。图片来自用户提供的角色怪物图标包，挑选正面角色图标和怪物图标，整理为9张按需加载的图集。未读到图标时显示槽位或配置ID，不补假角色。移除速度、力量、计时、胜负、护甲演示和对应旧图片；旧背包/目标开关及位置自动迁移。

敌人面板只显示准星中心射线实际命中的怪物，包含场景名称、距离、配置ID和可读到的实际生命值/上限。未命中敌人或数据过期时清空；读不到生命值时显示 HP --。通过实际碰撞变换与怪物根节点关系确认目标，避免把离准星最近的其它物体当作命中目标。队伍与敌人HUD独立于实体绘制开关。

披风改为实例化平面连续网格，优先使用人形胸背骨骼，其次查找通用骨架的Spine/Chest。找不到兼容骨骼时等待，不再按角色根节点固定高度创建。根据骨骼高度及缩放适配尺寸，切换角色、模型或Animator时重新挂接；移动速度驱动的柔性摆动与骨骼动作叠加。这是骨骼挂接和网格摆动，不是完整碰撞布料模拟。

本版仍限6d85e314…国服ARM64构建。已做构建、SDK地址校验和HUD回归；队伍链路、准星射线、怪物生命值及披风骨骼匹配尚待用户真机验收。源码继续维护在E:/genshen，未上传GitHub。

打包产物统一输出到源码目录的 dist/<版本号>/。执行 :lsp:assembleDebug 后自动汇总 APK 和源码包；构建缓存可继续使用外部目录。

## 3.11 目标识别与头像切人

敌人识别优先检测准星射线与实际模型渲染边界的交点，静态场景射线用于遮挡检查；缺少可读模型边界时才使用碰撞命中回退。相机视口偏移会换算到屏幕中心。重叠模型选取前方交点，不再只依赖近身碰撞体。边界判定是模型范围近似，不是逐三角形命中。

收起主菜单后可直接点队伍头像切人；当前角色的点击仅消耗触摸，拖动、取消和长按不会切换，界面编辑时仍用于拖动面板。点击记录当时的角色GUID和队伍槽位，游戏线程重新确认队伍和场景后调用现有切人控制器，所有忽略状态/冷却标志保持关闭；活动角色高亮以实际切换结果为准。过期、换队、冷却、角色死亡或当前场景限制时不会强制切换。日志关键字为SamsaraParty。

已做模型射线边界、头像触摸、过期/变更队伍和现有HUD回归测试，真实模型边界及游戏切人链路仍需真机验收。产物在源码目录dist/3.11，不上传GitHub。

## 3.12 发光描边与胶囊快捷按钮

Visual → Entity Glow（实体发光）默认开启，支持角色、怪物、自身的独立选择，默认粉色。长按可调整颜色、描边宽度、光晕范围、强度、距离和数量上限；所有选项自动保存。实现使用独立的外壳网格/材质，继承原模型骨骼并同步表情权重，内层明亮、外层逐渐减弱。保留深度遮挡，不改原角色材质或全局画面设置，也不会用方框代替模型轮廓。Shader或骨骼绑定接口不兼容时停用该效果并提示，日志关键字SamsaraGlow。实际光晕表现仍受游戏渲染管线影响。

为控制开销，默认距离45米、最多6个实体，每个实体最多4个主要网格，同时限制额外顶点预算；可在设置中调整距离和实体数。关闭效果、实体离开范围或切换模型时清理创建的外壳、材质和句柄。模型动画由相同骨骼驱动，不反复逐帧烘焙整个人物。

屏幕快捷按钮改为紧凑深灰圆角胶囊，只显示居中的功能名，宽度随文字调整，高度24dp；启用状态更亮，取消右侧拨动开关。点击切换、拖动位置和自动保存保持可用。

本次通过构建、SDK声明校验和界面回归；发光材质、骨骼外壳绑定与最终视觉效果仍需真机验收。对应游戏构建限制不变，产物放在dist/3.12，未上传GitHub。

### 3.13

Opai rows expose a + button for settings. Modern names open settings and right switches toggle features; closed settings windows can reopen. Shortcut pills preview above the menu and remain usable after hiding it; enabling a shortcut places it at the right edge. Glow shells inherit the source renderer layer instead of Ignore Raycast. Glow failures now report their preparation stage; real game rendering still requires device validation.

### 3.14

Entity cards and counters follow the active menu font, accent, rounded corners and UI scale. Names and details use separate lines; connectors and cards dim while the menu is open. All categories remain, including empty states. Unimplemented demo features and target filters are removed. HUD, interface settings, watermark, entity drawing, glow and cape remain. Existing keyed settings and positions continue loading; removed feature entries are ignored.

### 3.15

The 13 supplied feature controls use the existing three menu styles and all five categories. Combat contains Aura 1, Aura 2 and Attack Element; Movement contains Free Flight; Player contains Monster Camp, Auto Chest, Auto Pickup, Silent Anchors, Silent Pickup and Entity Spawn; Visual contains Custom Sky; Misc contains Story Skip and Dialogue Camera. Existing HUD, cape, ESP, glow, watermark and interface settings remain.

Long-press or use the settings entry to edit parameters. Random damage ranges and element pools appear only when their parent option is enabled. Dialogue Camera requires Story Skip; Restore Camera is a separate action. Flight uses the joystick, jump to ascend and sprint to descend. Spawn configuration IDs use a text dialog and preserve the full unsigned 32-bit value; Clear Spawned only targets objects tracked by this runtime.

Silent workflows are mutually exclusive. An empty Coordinate File selects live map anchors or nearby live pickup targets; the pickup radius is adjustable. The text dialog also accepts `x,y,z; x,y,z` routes, saved in private storage, or a basename already present in that private directory. Routes inherited from the supplied source retain their scene restrictions. Scanning and dispatch counts are status, not proof that a server accepted an operation.

Custom Sky offers Clouds and Columbina presets, rotation, day/night fading and a 30-second preview. Its source runtime is rebuilt; the supplied metadata adapter is a precompiled dependency without corresponding source (see NOTICE). That adapter supports 4KB memory pages only; it is kept as an optional asset and refused on 16KB-page systems, leaving the original sky in place. The module's own shared libraries are built with 16KB alignment. Sky assets, settings and route state stay in private app storage. No original ModGlass installation, account UI or remote service is required; runtime activation is limited to the existing package/process and exact supported ARM64 game build.

Validation covers compilation, package inspection and host UI/policy tests. None of the 13 game actions or the sky appearance has been verified on a device in this integration. Install the module update and fully restart the game before user testing. This version is not uploaded to GitHub.

### 3.16

Music Player is in Misc / Other. Tap the cover/title area of the music HUD to open the player, or use Open Music in its settings. Search a song or artist, select a result to play, or load a playlist by its numeric ID. NetEase Login shows a QR code; login is optional for public metadata and account/service access determines playable audio and preview limits. This version implements NetEase only.

The independent MusicHUD is enabled in HUD settings. It shows album art, song/artist, actual playback progress, previous/play-pause/next, synchronized LRC or YRC word highlighting, and translation or the next line. With the menu hidden, tap the progress bar or drag along it to seek; drag elsewhere on the card to move it. Position, volume, lyric offset and playback mode save automatically. The player panel also provides playback controls. Hiding the main menu keeps music/HUD active; pausing the host app pauses audio, and detaching disposes the player. Restoration loads the last queue/position paused, never autoplaying on startup.

Networking, login polling, metadata, lyrics and artwork requests run outside the render thread. Android MediaPlayer handles streaming and audio decode; the module does not take over the game's OpenAL/Unity audio system or change system volume. Lyrics use the real player clock. Unicode strings pass through JNI without splitting surrogate pairs. The existing embedded Noto Sans SC font now retains all 30,890 mappings for arbitrary Chinese titles and lyrics; no standalone font files are put in the APK.

Login sessions stay in the host app's private no-backup directory. Queue/settings use private preferences; no shared-storage files are written. DangoMusic GPL-3.0 attribution and ZXing Apache-2.0 notices are retained. Host tests cover lyric parsing/timing, invalid input, music touch routing, seeking, dragging and saved placement. Live unauthenticated checks exercised search, lyrics and audio URL resolution; no audio was downloaded or played during those checks. QR login, actual device audio, artwork upload and lifecycle behavior require user device testing. No device installation or GitHub upload was performed.

### 3.17

Playback now resolves the address with a visible stage, fetches audio on a background worker with CDN headers, bounded redirects and byte/time limits, then supplies a private local file descriptor to Android MediaPlayer. The card shows download progress and preparation status instead of remaining on an undifferentiated loading label. Player preparation has a 15-second timeout. Stopping, changing songs or disposing the view cancels stale downloads; current cache files are deleted after release, and incomplete files are never submitted. Network cache is limited to 64MB per song, with a 90-second overall download deadline and connection/read timeouts. Music remains paused on host backgrounding.

The Android APK ships ARM64 only, matching the supported game/device; host UI tests remain available. Portrait atlases are lossless WebP at their original dimensions, with decoded RGBA equality checked for all nine pages. Full embedded CJK glyph coverage and all features remain. Packaging is recreated from a clean app output directory to avoid carrying incremental ZIP gaps into the delivered APK. Live transport testing reads a bounded audio prefix and downloads a complete 10,831,725-byte sample into a temporary file, checks its audio header and deletes it; no audio is played. Metadata/lyric/URL and cache cancellation/size/truncation checks also pass. Actual device playback remains a user test. The APK is 33,176,263 bytes versus 60,349,060 bytes in 3.16 (about 45% smaller).


### 3.18

Pure LSPosed module: no launcher entry, Activity, standalone application interface or local preview. Enable it in LSPosed, select the game scope and fully restart the game. The injected menu, volume-key controls, independent HUDs and music remain. Android API 30+ / ARM64 is required; no claim is made that Android 17 has been tested.

Visual → UID Display (Chinese: 视觉 → UID 显示) has Hide and Custom Text modes. Long-press the row or open its settings, enter UID Text, and optionally apply it to the profile page. This changes local UI text only. Disabling restores the saved original text if the object still exists and its current text is still owned by this feature. Recreated UI objects are rediscovered. Settings and text save automatically in private storage.

Visual → Wide Angle offers Field of View 30–120, default 75 with the feature disabled. It handles both the Unity setter and the game's CameraStateData pipeline, copying the unboxed 0x168-byte argument and changing only its double Fov field. Closing the feature returns future calls to the game; the owned main-camera FOV is restored when it still matches the applied value. New display APIs require exact instruction profiles and the existing supported game build.

Columbina was inspected as a behavior reference (https://github.com/wanmian0323/Columbina, commit f293cc7421667ff79346adf19b668a90d5b60fcf). Its repository does not specify a license for its own code. No source was copied from it; the display implementation was independently written against the supplied SDK and local game ELF, with the module's existing runtime and hook infrastructure.

R8/resource shrinking, native size optimization and removal of preview code reduce the package. Full CJK uses the Android system font through the API 29+ font matcher with a menu-character embedded fallback. There are no standalone font files in the APK. Both sky images are now lossless WebP; their decoded RGBA equals the original PNG. They are converted to private PNG files for the existing sky adapter on first use. Portraits retain their original lossless pixel content.

Validation: Android assemble/lint, host interaction/context-recreation tests, camera-state byte preservation and invalid-value checks, 111 exact ARM64 instruction profiles, module metadata/DEX/manifest checks, APK signing and 16KB shared-library alignment. No device installation, in-game UID/FOV visual test, playback test or GitHub upload was performed for this build.


Visual → Show Paimon (显示派蒙) uses the current local avatar's AvatarPaimonAppear API. It first checks active normal/diving/kanban Paimon objects and only requests appearance when absent, at most once per three seconds. Disabling calls AvatarPaimonDisappear only if this feature requested her appearance for the same avatar instance/runtime ID. Existing visible Paimon is not taken over. Status distinguishes a visible object, an appearance request and waiting for the player. The switch and screen shortcut save automatically; appearance remains subject to the game scene and needs user device testing.


### 3.19

This is the game's own login QR flow, separate from the NetEase music login. On the pending original CN game account login screen, QR Login and Accounts entries appear at the bottom left. The module menu also provides Misc / Other → Save Game Accounts (自动存号), with Game QR Login and Saved Game Accounts actions in its settings. Long-press the row to open them. Its switch controls automatic saving and defaults on. No launcher or standalone Activity is added.

A confirmed QR is submitted to the game's Passport loginVerify with the matching STOKEN type; aid/mid and the SDK-selected account must match before LoginManager.autoLogin continues the original login flow. No successful game callback is fabricated. Official security or identity checks remain in the SDK. The QR is bound to the current official HTTPS host, passport app ID, client type, device context and original pending game callback. Requests use the SDK's own DS signer and JSON serialization. Pending requests expire after three minutes and are cancelled on refresh/close; responses are size-limited and redirects are not followed. Failed or stale callbacks do not trigger a new login.

After SDK verification, automatic saving retains the create response, confirmed scan response, account identity/session token, SDK context headers and verified account result in one encrypted local archive. When the SDK returns a refreshed STOKEN it is preferred on reuse; original scan data remains in the archive. It does not preserve unrelated scans, a network traffic history, passwords or data from other apps. Only account IDs, labels and timestamps are exposed by the account list. No credential or response body is logged or exported. At most 20 accounts are kept, rescanning the same account updates it without losing its label, and records can be renamed or deleted.

The archive is AES-256-GCM authenticated encryption with a random nonce per write and an AndroidKeyStore key, stored as `zako-game-accounts.bin` in the game's private no-backup directory. Writes replace atomically and temporary files contain ciphertext only. Corrupt/unreadable archives are retained rather than silently overwritten. Clearing game data, losing the keystore key or uninstalling the host may make saved credentials unavailable. No account data is included in build artifacts or source archives.

Select a saved account after returning to the original game login screen; the saved credential is submitted to the original SDK for server verification again. Expired/revoked credentials require a new scan. Saved QR codes are not reusable authorization, and a saved login does not promise permanent validity. The module never forces logout or switches an active game session.

The Java SDK integration is independently implemented after inspecting Columbina commit f293cc7421667ff79346adf19b668a90d5b60fcf; no unlicensed source file is copied. Host tests cover official endpoint/QR binding, response and token types, device headers, refreshed-token identity, encrypted archive round trips, no plaintext secrets, random nonces, tamper/wrong-key rejection, preservation on read errors, labels, account limits and deletion. UI tests cover dispatch and automatic-save persistence. The APK is built and inspected; real scanning, SDK callbacks, keystore behavior and returning to the game require user device testing. No account login, device installation or GitHub upload was performed.


### 3.20

The existing EnemyHUD setting and saved anchor are retained, displayed as Aura Targets / 光环目标. Its source is now successful local attack submissions from Aura 1 and Aura 2, rather than the camera reticle. Each new submitted attack batch replaces that aura's previous selected set; live health/distance refresh between batches. No nearby enemy is selected merely for being in range. Dead, out-of-range, despawned, identity-changed and stale targets are dropped, and disabling an aura hides its entries. Shared targets across both auras are deduplicated. Local submission success is not proof of server-side damage acceptance.

At most three cards are drawn. More targets rotate through these three slots every 2.5 seconds, with the cycle reset when the target identity set changes. Cards follow the active Opai/Modern/Neverlose palette and show actual portrait, identity, HP and distance. The three-card stack fits screen bounds while preserving the saved anchor; the dynamic island keeps its independent foreground anchor. Aura 1's game base context is now initialized before dispatch and target sampling.

Watermark visibility is derived from the Exclude From Capture setting: off forces the watermark visible; on hides it. The manual watermark switch is hidden in every theme; settings remain accessible. Watermark screen shortcuts and hotkey binding are disabled and cannot bypass the policy. Either aura works independently; enabling both is not required. Opacity, text size and movement speed remain configurable and saved. The condition follows the requested setting; the existing experimental capture-exclusion support still depends on the OS, and enabling it does not establish that a recorder actually excludes the layer.

Host regressions cover multiple submitted targets, three-card limits, rotation coverage, cross-aura deduplication, stale/dead/out-of-range/scene-change removal, reticle independence, all three themes and mandatory watermark transitions. Android build/lint/package checks are also performed. No device installation, in-game damage/target visual test or screen-recording validation was performed; user device testing is required. This build remains local and is not uploaded to GitHub.


### 0721 Release

Application ID is now `esp.zako.genshen`, versionName `0721`, versionCode `721`. Install and enable the new module package in LSPosed with the existing `com.miHoYo.Yuanshen` scope, and disable the old module before restarting the game. This is a distinct Android package. Internal Java/JNI namespaces remain unchanged so module entry and native method bindings remain compatible.

Watermark appearance is compiled as fixed constants: opacity 0.18, text size 14 density-scaled units and diagonal movement speed 18 density-scaled units per second. No appearance controls, independent toggle, screen shortcut or hotkey are offered. Existing saved appearance values are ignored. Visibility is controlled only by Exclude From Capture: off shows the watermark, on hides it. Fixed display values do not change the existing OS-dependent capture-exclusion implementation.

The signed release variant has debuggable=false and jniDebuggable=false, with R8, resource shrinking and stripped packaged native libraries. The release key is independent of the Android debug key, kept under `.signing/` locally and excluded from Git and source packages. To build from the source archive, provide `.signing/release.properties` with storeFile (relative to `.signing/`), storePassword, keyAlias and keyPassword, plus that keystore. Keep the original key to sign compatible future updates. Output is `dist/0721/Zako-Genshen-0721-release.apk`.

Validation covers host UI/context recovery, absence of watermark appearance controls, mandatory capture-linked visibility, Android release assembly/lint, package ID/version/manifest debug flags, signing certificate, source archive exclusion of signing material, font packaging and 16KB native-library alignment. No installation or in-game test is performed for this release, and no GitHub upload is made.


### 0721 window-coordinate fix (versionCode 722)

The application ID, release signing key and versionName remain esp.zako.genshen / 0721. The internal versionCode increases to 722 so this build can replace the initial release.

A third-party report on Redmi Turbo 4 Pro / Android 17 described off-screen UI and incorrect touches in fullscreen, with correct alignment after entering a 4:3 small window. The old implementation used Surface buffer dimensions as ImGui's display dimensions while sending unconverted View-local MotionEvent coordinates. Those dimensions are not guaranteed to match under resizing or compatibility scaling. This is a confirmed implementation defect; it is not a device reproduction or proof that this was the only cause on the reported phone.

The overlay is attached to the Activity content container when available. An immutable geometry snapshot records the actual laid-out View width/height and density. ImGui layout and all menu/shortcut/party/music touch regions use these same local pixels. The active EGL surface width/height is queried on the render thread; OpenGL uses that framebuffer size and ImGui DisplayFramebufferScale applies independent X/Y buffer scaling, including scaled and nonmatching aspect ratios. No game manifest or forced 4:3 mode is applied.

Resizing or density/configuration changes invalidate old hit regions and pending gesture coordinates. The renderer clears previous button/drag, settings slider, floating-window, party, music and shortcut input state before using the new geometry. Events from an older geometry snapshot are ignored. New touches use newly rendered regions. Context recreation also invalidates old hit regions. ZakoViewport logs only changed View/buffer dimensions and density, with no account information.

Host checks cover 88 geometry cases and native UI interaction across fullscreen, 4:3 small-window, portrait, differently scaled buffers and nonuniform framebuffer scales. They verify menu taps, shortcut hits, framebuffer dimension conversion and drag cancellation after a resize. Build/lint, release metadata/signature and source-package checks are repeated. No device is installed or operated; Android 17 and the reported Redmi behavior require user device confirmation.

References: Android GLSurfaceView.Renderer surface-change lifecycle (https://developer.android.com/reference/android/opengl/GLSurfaceView.Renderer) and game window resizability guidance (https://developer.android.com/games/develop/multiplatform/support-large-screen-resizability).


### 0721 three-theme resize adaptation (versionCode 723)

Opai, Modern and Neverlose now share window-layout transition handling. Within a running game process, the module remembers positions for visited View size/density/UI-scale combinations, so clamping in a small window does not overwrite the fullscreen positions. A newly encountered size projects positions into the available space; returning to a remembered size restores its panel, HUD, shortcut, style-offset and popup coordinates. The bounded cache keeps the initial viewport and recent layouts. The existing private configuration still saves the current layout. This does not claim a separate persistent profile for every window size across process termination.

Modern floating settings windows are re-bounded every frame after resizing, including their height and scroll extent. Their outside-click check uses the displayed, clamped main-window rectangle. Menu-title hit regions for all three styles and Modern popups are exported from the same transformed drawing coordinates used by ImGui; Android no longer estimates title locations from screen proportions. Touch/drag cancellation continues to apply when actual View size/density changes, without cancelling a UI-scale slider merely for adjusting its value.

The repeated-switch regression matrix runs all three themes at UI Scale 0.6/1.0/1.5, with three rounds through phone 4:3 small-window, portrait, tablet fullscreen, tablet small-window and phone fullscreen (135 transitions per test mode). It checks every menu/popup stays in the View, taps the real feature switches and drags actual title regions after each transition, and verifies restored fullscreen panel/HUD/shortcut/Modern-popup placement. The same matrix runs with and without ImGui context recreation. It supplements the View/EGL geometry checks from versionCode 722.

Release package/signature/versionName remain unchanged; versionCode becomes 723 for an installable update. Android assembly/lint, package inspection and host regressions pass. These simulations do not establish universal OEM compatibility. No phone/tablet, Android 17 or Redmi Turbo 4 Pro device test is performed; users should still verify fullscreen↔small-window switching on their devices.
