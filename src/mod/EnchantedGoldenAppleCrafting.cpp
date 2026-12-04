#include "mod/EnchantedGoldenAppleCrafting.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/player/PlayerPickUpItemEvent.h"
#include "ll/api/i18n/I18n.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/shared_types/legacy/LevelSoundEvent.h"
#include "mc/network/packet/ToastRequestPacket.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/Level.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class Container; // 仅作引用参数，前向声明即可

namespace egac {

namespace {

// 触发成就的物品：附魔金苹果
constexpr const char* kTargetItem = "minecraft:enchanted_golden_apple";

// 按世界存档持久化：worldId -> 已获得成就的玩家 UUID
std::unordered_map<std::string, std::vector<std::string>> gGrantedByWorld;
std::filesystem::path                                     gDataPath;

// 自写持久化，避开 ll::config / ll::reflection（那套符号在部分 LeviLamina 版本未导出，会导致 DLL 加载失败）
void loadGranted() {
    std::ifstream in(gDataPath);
    if (!in) {
        return;
    }
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('|');
        if (pos == std::string::npos) {
            continue;
        }
        gGrantedByWorld[line.substr(0, pos)].push_back(line.substr(pos + 1));
    }
}

void saveGranted() {
    std::ofstream out(gDataPath, std::ios::trunc);
    if (!out) {
        return;
    }
    for (auto& [world, uuids] : gGrantedByWorld) {
        for (auto& uuid : uuids) {
            out << world << '|' << uuid << '\n';
        }
    }
}

// 授予成就：按世界去重 + 个人消息 + 全服广播 + 音效
void grantAchievement(Player& player) {
    auto& logger = EnchantedGoldenAppleCrafting::getInstance().getSelf().getLogger();

    auto level = ll::service::getLevel();
    if (!level) {
        return;
    }

    const std::string worldId = level->getLevelId(); // 当前世界的唯一 ID
    const std::string uuid    = player.getUuid().asString();

    auto& list = gGrantedByWorld[worldId];
    if (std::find(list.begin(), list.end(), uuid) != list.end()) {
        logger.debug("Player {} already got the achievement in this world, skip", player.getRealName());
        return;
    }
    list.push_back(uuid);
    saveGranted();

    logger.info("Player {} earned the achievement", player.getRealName());

    // 1) 原生成就 toast（标题/内容按玩家语言 i18n；\uE10A 是游戏内置"工作台"字形）
    const std::string toastTitle = std::string(ll::i18n::getInstance().get(
        "ench_golden_apple_crafting.toast.title",
        player.getLocaleCode()
    ));
    const std::string toastContent = std::string(ll::i18n::getInstance().get(
        "ench_golden_apple_crafting.toast.content",
        player.getLocaleCode()
    ));
    ToastRequestPacket(toastTitle, toastContent).sendTo(player);

    // 2) 聊天栏全服广播（按每个玩家自己的语言翻译，文件在 lang/<locale>.json）
    const std::string achieverName = player.getRealName();
    level->forEachPlayer([&achieverName](Player& p) {
        const std::string tmpl = std::string(ll::i18n::getInstance().get(
            "ench_golden_apple_crafting.chat.achievement",
            p.getLocaleCode()
        ));
        p.sendMessage(fmt::format(fmt::runtime(tmpl), achieverName));
        return true; // 继续遍历
    });

    // 3) 升级音效
    level->playSound(
        SharedTypes::Legacy::LevelSoundEvent::LevelUp,
        player.getPosition(),
        1.0f,
        1.0f
    );
}

} // namespace

// Hook 玩家背包槽位变化：合成、开箱、拾取、指令给予等“获得物品”都会经过这里。
LL_TYPE_INSTANCE_HOOK(
    PlayerInventoryChangedHook,
    ll::memory::HookPriority::Normal,
    Player,
    &Player::inventoryChanged,
    void,
    Container&       container,
    int              slot,
    ItemStack const& oldItem,
    ItemStack const& newItem,
    bool             forceBalanced
) {
    if (newItem.getTypeName() == kTargetItem) {
        grantAchievement(*this);
    }
    origin(container, slot, oldItem, newItem, forceBalanced);
}

EnchantedGoldenAppleCrafting& EnchantedGoldenAppleCrafting::getInstance() {
    static EnchantedGoldenAppleCrafting instance;
    return instance;
}

bool EnchantedGoldenAppleCrafting::load() {
    // 加载 lang/ 下的翻译文件（ll/api/i18n）
    if (auto res = ll::i18n::getInstance().load(getSelf().getLangDir()); !res) {
        getSelf().getLogger().error("i18n load failed");
        res.error().log(getSelf().getLogger());
    }

    gDataPath = getSelf().getConfigDir() / "granted.txt";
    std::error_code ec;
    std::filesystem::create_directories(gDataPath.parent_path(), ec);
    loadGranted();
    getSelf().getLogger().info("Enchanted Golden Apple Crafting loaded. Data: {}", gDataPath.string());
    return true;
}

bool EnchantedGoldenAppleCrafting::enable() {
    // 1) 保险：内置的“拾取物品”事件（捡起掉落物必然触发）
    ll::event::EventBus::getInstance().emplaceListener<ll::event::player::PlayerPickUpItemEvent>(
        [](ll::event::player::PlayerPickUpItemEvent& ev) {
            if (ev.itemActor().item().getTypeName() == kTargetItem) {
                grantAchievement(ev.self());
            }
        }
    );

    // 2) 主力：hook 背包槽位变化（合成/开箱/拾取/指令都会经过这里）
    static ll::memory::HookRegistrar<PlayerInventoryChangedHook> inventoryHookRegistrar;

    getSelf().getLogger().info("Enchanted Golden Apple Crafting enabled (hook + pickup event active).");
    return true;
}

bool EnchantedGoldenAppleCrafting::disable() {
    getSelf().getLogger().debug("Disabling...");
    return true;
}

} // namespace egac

LL_REGISTER_MOD(egac::EnchantedGoldenAppleCrafting, egac::EnchantedGoldenAppleCrafting::getInstance());
