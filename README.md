# Enchanted Golden Apple Crafting（LeviLamina 版）

把原基岩版 addon（“附魔金苹果合成与成就”）改写为 **LeviLamina 客户端模组（C++）**：

- 恢复附魔金苹果的合成配方（8 个金块 + 1 个苹果 → 附魔金苹果）。
- 玩家获得附魔金苹果时授予「君临天下」成就（聊天栏提示 + 全服广播 + 升级音效，按世界各一次）。

## 关键前提（踩过的坑）

- **必须带 `MemoryOperators.cpp`**：LeviLamina 拒绝加载没有统一内存分配算子
  （`ll_memory_operator_overrided`）的 DLL，报
  “isn't using the unified memory allocation operator”。`src/mod/MemoryOperators.cpp` 就干这个。
- **不要用 `ll::config` / `ll::reflection`**：部分 LeviLamina 版本的 DLL 未导出
  `ll::reflection::makeDeser*`，用了会导致 DLL 加载失败（"specified procedure could not be found"）。
  本项目改为自己写文本文件持久化。
- **配方放 `behavior_packs/`**：`data/` 是模组的数据目录（DLL 用），不是行为包；
  配方必须在 `behavior_packs/<包名>/`（带行为包 `manifest.json`），由 LeviLamina 自动加载。
- **目标平台是客户端**：`--target_type=client`，配 LeviLauncher 客户端。
- **版本必须匹配**：本仓库锁 `LeviLamina 1.8.0-rc.2`（对应 Minecraft 1.21.124）。

## 目录结构

```
LeviLamina/
├─ xmake.lua                          # xmake 构建脚本（默认 target_type=client）
├─ manifest.json                      # 模组清单（构建时由 modpacker 填充占位符）
├─ lip.toml                           # lip 打包/发布配置
├─ pack.ps1                           # 组装完整模组文件夹并打成 zip
├─ .github/workflows/                 # CI：构建 / 发布
├─ src/mod/
│  ├─ EnchantedGoldenAppleCrafting.h
│  ├─ EnchantedGoldenAppleCrafting.cpp   # 模组入口 + 成就逻辑
│  └─ MemoryOperators.cpp                # 统一内存分配算子（加载必需）
├─ behavior_packs/                       # 配方行为包
│  └─ enchanted-golden-apple-crafting/
│     ├─ manifest.json
│     └─ recipes/craft_enchanted_golden_apple_with_apple.json
├─ resource_packs/                       # 成就弹窗 UI（原版右上角 toast）
│  └─ enchanted-golden-apple-crafting/
│     ├─ manifest.json
│     ├─ ui/hud_screen.json
│     └─ texts/*.lang
├─ lang/                                # 成就广播的多语言翻译（ll::i18n）
│  ├─ en_US.json
│  ├─ zh_CN.json
│  ├─ zh_TW.json
│  └─ zh_HK.json
└─ docs/
   └─ native-recipe-registration.md      # 原生配方注册 API 参考（可选）
```

## 构建

环境要求：Visual Studio 2022+（桌面 C++ 工作负载）、LLVM（clang-cl 在 PATH）、xmake ≥ 3.0。

```powershell
cd LeviLamina
xmake f -c -y -p windows -a x64 -m release --target_type=client
xmake
```

`xmake` 会在 `bin/enchanted-golden-apple-crafting/` 生成模组文件夹。

## 打包

```powershell
.\pack.ps1
```

会把 `behavior_packs/` 一并放进 `bin/enchanted-golden-apple-crafting/`，再打包成
`dist/enchanted-golden-apple-crafting-client-windows-x64.zip`。

## 安装（客户端）

把 `bin/enchanted-golden-apple-crafting/` 整个文件夹放进客户端实例的 `mods/`：

```
<客户端实例>\mods\enchanted-golden-apple-crafting\
   ├─ enchanted-golden-apple-crafting.dll
   ├─ manifest.json
   └─ behavior_packs\enchanted-golden-apple-crafting\   （配方，自动加载）
```

或用 LeviLauncher 的插件管理安装发布的 zip。

## 成就逻辑

- Hook `Player::inventoryChanged`（合成/开箱/拾取/指令都会改变背包槽位）+ 内置
  `PlayerPickUpItemEvent` 兜底。
- 按**世界**去重：`config/granted.txt` 记录 `世界ID|玩家UUID`，换新世界可再次获得，同世界重启不重复。
- 触发时：右上角成就弹窗（资源包）+ 全服广播（按每个玩家语言翻译）+ `LevelUp` 音效。

> 1.8.0 / 1.21.124 的 `ToastRequestPacket` 构造接口不可用，所以弹窗用 `SetTitlePacket(Actionbar, "egac.toast")`
> 触发 `resource_packs/` 里的 `ui/hud_screen.json` 自定义 toast 来还原原版效果。

## i18n

广播文案走 `ll::i18n`：`lang/<locale>.json` 按玩家 `Player::getLocaleCode()` 翻译，`{}` 为玩家名占位符。

## 配方

`behavior_packs/enchanted-golden-apple-crafting/recipes/…`：`AAA / ABA / AAA`，`A`=金块，`B`=苹果。

LeviLamina 模组（DLL）没有可用的原生注册配方 API（`Recipes::addShapedRecipe` 标 "not available"），
所以配方走数据驱动行为包；原生路线参考见 [`docs/native-recipe-registration.md`](docs/native-recipe-registration.md)。

## 与原 addon 的对应关系

| 原 addon | 本模组 |
| --- | --- |
| 行为包配方 JSON | `behavior_packs/enchanted-golden-apple-crafting/recipes/…` |
| `system.runInterval(…, 20)` 扫描背包 | hook `Player::inventoryChanged` + `PlayerPickUpItemEvent` |
| `player.getDynamicProperty(FLAG_KEY)` 去重 | `config/granted.txt`（按世界持久化 UUID） |
| `world.sendMessage(...)` 广播 | `Level::forEachPlayer` + `Player::sendMessage`（i18n 按玩家语言） |
| `player.playSound("random.levelup")` | `Level::playSound(LevelSoundEvent::LevelUp, …)` |
| 资源包 HUD 成就弹窗 | `resource_packs/` 里的 `ui/hud_screen.json` + actionbar 触发 |

## 许可

可沿用原 addon 的许可；模组模板本体为 CC0，可自行选择许可证。
