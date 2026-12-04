# 原生配方注册参考（可选）

> 说明：LeviLamina 当前（26.x / BDS 1.21.x）**没有为“新增合成配方”提供高层封装**。
> 底层 `Recipes::addShapedRecipe` 需要一个 `ShapedRecipe` 构造回调，而 `ShapedRecipe` 的构造函数
> 以及 `RecipeIngredient` / `RecipeIngredientCount` 的默认构造函数在部分 SDK 版本中**并未导出**，
> 因此下面的代码是**参考实现**，请务必对照你服务器 SDK 里的
> `src/mc/world/item/crafting/Recipes.h`、`ShapedRecipe.h`、`RecipeIngredient.h` 调整后才能编译。
>
> 最稳妥的做法是继续使用随附的 **数据驱动配方**（`pack/recipes/…`），LeviLamina 服务器同样会加载
> 行为包里的配方，无需写原生代码。

## 相关头文件（当前 LeviLamina）

- `mc/world/item/crafting/Recipes.h` —— `Recipes::addShapedRecipe`
- `mc/world/item/crafting/ShapedRecipe.h`
- `mc/world/item/crafting/Recipe.h` —— `Recipe::ConstructionContext`
- `mc/world/item/crafting/RecipeIngredient.h`
- `mc/world/item/crafting/RecipeUnlockingRequirement.h`
- `mc/world/item/ItemInstance.h`
- `mc/world/item/ItemDescriptor.h`
- `mc/deps/core/sem_ver/SemVersion.h`
- `mc/deps/core/string/HashedString.h`

获取配方注册表：

```cpp
#include "ll/api/service/Bedrock.h"
#include "mc/world/level/Level.h"

if (auto level = ll::service::getLevel()) {
    Recipes& recipes = level->getRecipes(); // Level::getRecipes() -> Recipes&
    // ...
}
```

## `Recipes::addShapedRecipe` 签名（三行版本）

```cpp
void addShapedRecipe(
    std::string                         recipeId,
    ItemInstance const&                 result,
    std::vector<std::string> const&     rows,   // 每行一个字符串，如 "AAA"
    std::vector<Recipes::Type> const&   types,  // 字符 -> 物品
    std::vector<HashedString> const&    tags,
    int const                           priority,
    std::function<std::unique_ptr<ShapedRecipe>(
        std::string, int, int,                       // id, width, height
        std::vector<RecipeIngredient> const&,          // ingredients
        std::vector<ItemInstance> const&,              // results
        HashedString, bool, int,                       // tag, assumeSymmetry, priority
        mce::UUID const*,
        RecipeUnlockingRequirement const&,
        SemVersion const&
    )>                                  constructor,
    RecipeUnlockingRequirement const&   unlockingReq,
    SemVersion const&                   formatVersion,
    bool const                          assumeSymmetry
);
```

## 参考实现（Best-effort，未编译验证）

```cpp
#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/sem_ver/SemVersion.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/platform/UUID.h"
#include "mc/world/item/ItemDescriptor.h"
#include "mc/world/item/ItemInstance.h"
#include "mc/world/item/crafting/Recipe.h"
#include "mc/world/item/crafting/RecipeIngredient.h"
#include "mc/world/item/crafting/RecipeUnlockingRequirement.h"
#include "mc/world/item/crafting/Recipes.h"
#include "mc/world/item/crafting/ShapedRecipe.h"
#include "mc/world/level/Level.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace egac {
namespace {

// 构造一个“单个物品”的配方原料（无 NBT、无特殊 aux）。
// 注意：依赖 RecipeIngredient 的拷贝构造以及 ItemDescriptor 的赋值运算，
//       具体取决于你 SDK 中 ItemDescriptorCount / RecipeIngredient 的导出情况。
RecipeIngredient makeIngredient(std::string_view name, int count) {
    RecipeIngredient ingredient = RecipeIngredient::EMPTY_INGREDIENT();
    static_cast<ItemDescriptor&>(ingredient) = ItemDescriptor(name, 0);
    ingredient.mStackSize = static_cast<ushort>(count);
    return ingredient;
}

} // namespace

void registerRecipe() {
    auto level = ll::service::getLevel();
    if (!level) {
        return;
    }
    Recipes& recipes = level->getRecipes();

    // 结果：1 个附魔金苹果
    ItemInstance result;
    result.reinit("minecraft:enchanted_golden_apple", 1, 0);

    std::vector<ItemInstance> results{result};

    // 3x3 配方：8 个金块围 1 个苹果
    std::vector<std::string> rows = {"AAA", "ABA", "AAA"};

    std::vector<Recipes::Type> types;
    types.push_back(Recipes::Type{nullptr, nullptr, makeIngredient("minecraft:gold_block", 1), 'A'});
    types.push_back(Recipes::Type{nullptr, nullptr, makeIngredient("minecraft:apple", 1), 'B'});

    RecipeUnlockingRequirement unlocking;
    unlocking.mContext = RecipeUnlockingRequirement::UnlockingContext::AlwaysUnlocked;

    SemVersion formatVersion(1, 21, 0);

    recipes.addShapedRecipe(
        "egac:craft_enchanted_golden_apple",
        result,
        rows,
        types,
        {},   // tags
        0,    // priority
        [](std::string                          id,
           int /*width*/,
           int /*height*/,
           std::vector<RecipeIngredient> const& ingredients,
           std::vector<ItemInstance> const&     results_,
           HashedString                         tag,
           bool /*assumeSymmetry*/,
           int                                  priority,
           mce::UUID const*                     uuid,
           RecipeUnlockingRequirement const&    unlockingReq,
           SemVersion const&                    fmt) -> std::unique_ptr<ShapedRecipe> {
            Recipe::ConstructionContext ctx;
            ctx.recipeId             = std::move(id);
            ctx.ingredients          = ingredients;
            ctx.results              = Recipe::Results(results_);
            ctx.tag                  = std::move(tag);
            ctx.priority             = priority;
            ctx.uuid                 = uuid;
            ctx.unlockingRequirement = unlockingReq;
            ctx.formatVersion        = fmt;
            return std::make_unique<ShapedRecipe>(std::move(ctx));
        },
        unlocking,
        formatVersion,
        false // assumeSymmetry
    );
}

} // namespace egac
```

## 为什么默认不编译这段代码

- `ShapedRecipe` 的构造函数在当前 `main` 分支头文件里**没有声明**，`std::make_unique<ShapedRecipe>(…)` 很可能无法编译。
- `RecipeIngredient` / `ItemDescriptorCount` 的默认构造函数被标注为 `prevent constructor by default`，直接构造原料可能链接失败。
- 这两点是 BDS 版本相关的 ABI 细节，LeviLamina 会随 BDS 更新而变动。

因此仓库默认使用**数据驱动配方**（`pack/`），它稳定、跨版本、且与 LeviLamina 服务器完全兼容。
