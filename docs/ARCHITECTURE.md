# STS-RL-Env 架构设计文档

本文只描述模块边界、状态机流转、写入约定与数据驱动管线；具体 API 签名与钩子速查见 [API_DICTIONARY.md](API_DICTIONARY.md)，资产明细以 [../data/](../data/) 与 [../src/generated/vocab.json](../src/generated/vocab.json) 为单一真源。

## 1. 模块边界与目录结构

```text
src/
├── engine/          # GameEngine：顶层聚合（非单例，支持 RL 多实例并行）
├── state/           # RunState（局外持久层）与 CombatState（单场战斗易失层）
├── flow/            # RunFlow（局外 9 态）与 CombatFlow（局内阶段机）
├── action/          # ActionManager、原子 Action 与 PlayerActions / RunActions 门面
├── event/           # EventBus（28 个频道，Erase-Remove 自清理）
├── core/            # Types / Queries（9 种表单）/ RandomManager（13 路 RNG）/ ForwardDeclarations
├── rules/           # BasicRules：注册战斗阶段基础规则到 EventBus
├── room/            # EventSystem、AbstractEvent 与 Act 1 事件/神龛实现
├── system/          # DeckSystem / EncounterSystem / RewardSystem（ActionSystem.h 为遗留未引用）
├── card/ power/ relic/ potion/ character/ intent/ map/ rl/ utils/
├── generated/       # tools/gen_data.py 生成的 *.gen.{h,cpp} 与 vocab.json（勿手改）
├── gamestate/       # 遗留 GameState（仅少量旧头文件 #include 及 CMake 编译残留，新代码禁用）
└── test/            # Catch2 测试（unit/ + integration/）
```

| 层次 | 关键类 / 文件 | 职责边界 |
| --- | --- | --- |
| 顶层聚合 | [GameEngine.h](../src/engine/GameEngine.h) | 持有 `runState`、`combatState`、`actionManager`、`eventBus`；`startNewRun` 清空残留并重置 `eventBus`，`endCombat` 执行 `cleanup` 并清队列 |
| 持久层 | [RunState.h](../src/state/RunState.h) | 纯数据容器：玩家引用、金币、主牌组、遗物、药水、地图、遭遇队列、事件/奖励/商店/宝箱/选牌上下文（`std::optional`）、13 路 RNG |
| 易失层 | [CombatState.h](../src/state/CombatState.h) | 纯数据容器：回合与胜负/击杀标记、5 个牌堆（`drawPile`/`hand`/`discardPile`/`exhaustPile`/`limbo`）、`combatRng`、`StatePhase`、选牌上下文 |
| 局外流程 | [RunFlow.h](../src/flow/RunFlow.h) | 驱动 `RunPhase` 9 态流转、节点进入、事件选项派发、每层 RNG 派生与战斗收尾 |
| 局内流程 | [CombatFlow.h](../src/flow/CombatFlow.h) | 驱动 `BattlePhase` 10 态轮转、发布阶段事件、执行 SBA 死亡检查；禁止依赖具体 Action 头文件 |
| 局内执行 | [ActionManager.h](../src/action/ActionManager.h) | 驱动 `AbstractAction` 队列执行（队尾/队头/批次插入、防死锁看门狗、阻塞等待） |
| 外部操作门面 | [PlayerActions.h](../src/action/PlayerActions.h) / [RunActions.h](../src/action/RunActions.h) | 分别收口局内与局外的玩家/外部写操作，集中做合法性校验与单点拦截 |
| 内容生成 | [EncounterSystem.h](../src/system/EncounterSystem.h) / [RewardSystem.h](../src/system/RewardSystem.h) / [EventSystem.h](../src/room/EventSystem.h) | 生成遭遇、战利品、宝箱、商店、变化卡牌与事件派发 |

> **遗留说明**：`src/system/ActionSystem.h` 已无任何外部调用；`src/gamestate/GameState.*` 已被 `CombatState` 替代（目前仅剩 `PlayerActions.cpp`、`IntentBrain.cpp`、`ActionSystem.h` 含旧 `#include` 及 `CMakeLists.txt` 仍参与编译）。

## 2. 局外 / 局内双状态机

### 2.1 RunFlow（`RunPhase` 9 态）

`RunPhase` 定义于 [RunState.h](../src/state/RunState.h)，完整 9 态为：

`MAP` · `COMBAT` · `REWARD` · `REST` · `TREASURE` · `SHOP` · `EVENT` · `DECK_SELECT` · `RUN_OVER`

核心流转规则（见 [RunFlow.cpp](../src/flow/RunFlow.cpp)）：

- **`startNewRun`**：先调用 `engine.startNewRun(seed)` 清理上局 `combatState`、`actionManager` 与 `eventBus`，再调用 `RunActions::clearTransientContexts(run)` 清空全部 6 个局外临时上下文（`rewardCtx`、`pendingEventReward`、`treasureCtx`、`shopCtx`、`eventCtx`、`deckSelectCtx`），应用 Ascension 14（减最大生命）与 Ascension 6（按折后最大生命扣起始血量），注册 `BasicRules` 并通过 `RunActions::grantRelic` 发放 `cdef.startingRelic`（如铁甲 `BURNING_BLOOD`），最后生成地图、Act 遭遇队列与事件队列。
- **`enterNode`**：校验可达性（`y == kBossLayer (15)` 为 Boss 节点），`UNKNOWN` 节点经 `EventSystem::rollUnknownRoom` 分流为普通战 / 商店 / 宝箱 / 事件；战斗节点派生独立楼层 RNG 并切至 `COMBAT`。
- **`chooseEventOption`**：事件实现（[AbstractEvent.h](../src/room/AbstractEvent.h)）只返回 `EventOutcome`，**不得直接修改 `run.phase`**；`EventSystem::chooseOption` 返回 `std::optional<EventOutcome>` 以拒绝非法选项索引；若触发事件战斗，暂存 `pendingEventReward` 并由 `RunFlow` 切入 `COMBAT`。
- **`tick` / `finalizeCombat`**：`COMBAT` 阶段委托给 `CombatFlow::tick`；一旦进入 `BattlePhase::BATTLE_END`，先补跑一次 `BATTLE_END` 分支触发 `PHASE_BATTLE_END` 并排空动作队列，读取胜负/击杀状态后调用 `engine.endCombat()` 清理易失层并重置 `CombatFlow` 为 `BATTLE_START`，再跳转至 `RUN_OVER`（死亡或击败 Boss，同时调用 `RunActions::clearTransientContexts(run)`）、`REWARD`（有击杀奖励）或 `MAP`（如小偷全逃无奖励）。
- **局外死亡收口**：局外扣血统一走 `RunActions::loseHpOutOfCombat`，血量归零时置 `RunPhase::RUN_OVER` 与 `isVictory = false`。

### 2.2 CombatFlow（`BattlePhase` 10 态 + `StatePhase` 子状态）

```text
BATTLE_START
  → ROUND_START
  → PLAYER_TURN_START
  → PLAYER_ACTION (子状态 StatePhase::PLAYING_CARD / WAITING_FOR_CARD_SELECTION)
  → PLAYER_TURN_END
  → MONSTER_TURN_START
  → MONSTER_TURN
  → MONSTER_TURN_END
  → ROUND_END → ROUND_START ...
  → BATTLE_END
```

边界职责：

- `CombatFlow` 是“瞎子广播员”：不 `#include` 任何具体 Action 头文件，只负责推进阶段、发布 `PHASE_*` / `ON_TURN_*` / `ON_ROUND_END` 事件、调用 `ActionManager::executeUntilBlocked` 与执行 SBA 检查（死亡判定、首次播报 `ON_MONSTER_DEATH`、在事件发布**之后**调用 `clearPowers`）。
- 玩家在 `PLAYER_ACTION` 中的子状态由 `CombatState::currentPhase`（`StatePhase`）承载：自由出牌为 `PLAYING_CARD`，请求选牌挂起队列时切为 `WAITING_FOR_CARD_SELECTION`；`ActionManager::executeUntilBlocked` 仅在 `PLAYING_CARD` 状态下推进队列（内置 `MAX_LOOPS = 1000` 看门狗防死锁）。
- 动作完成时 `ActionManager` 依次触发 `sbaGlobalCheck` 和 `checkBattleEndCondition`，置 `BattlePhase::BATTLE_END` 后交由 `RunFlow::finalizeCombat` 回收。

## 3. 单写入口约定（Plan A）

### 3.1 局内：Action 队列中心化

所有战斗状态变更必须通过 `AbstractAction` 派生类进入 `engine.actionManager`：

- `update(GameEngine&) -> bool`：`true` 表示当帧完成；`false` 表示阻塞并保留 `currentAction`（如 `RequestCardSelectionAction`）。
- 复合委托模式（如 `RandomDamageAction`、`PlayCardAction`）：父 Action 当帧入队子 Action 并返回 `true`；需要保持内部 FIFO 顺序抢占队头时使用 `ActionManager::runAsFrontBatch`。
- 选牌结算（`PlayerActions::chooseCards`）：按 `choiceIndices` 倒序调用 `addActionToFront`，恢复原选择顺序执行。
- **`LambdaAction` 生命周期铁律**：严禁 `[&]` 引用捕获局部变量（Action 延迟执行会导致悬垂引用），必须按值捕获；施法者由内部 `std::weak_ptr<Character>` 托管并在回调执行前 `lock()` + 判活。
- **药水使用顺序**：见 [PlayerActions.cpp](../src/action/PlayerActions.cpp)，校验 `PLAYING_CARD` / `isPlayerTurn` / 背包存在 / 目标合法后，**先从 `runState->potions` 执行 `erase`**，再发布 `ON_POTION_USED` → 调用 `potion->use(engine, target)` → `executeUntilBlocked`。这样可避免回调或药水修改 `potions` 导致迭代器悬垂（药水对象由按值传入的 `shared_ptr` 保活）。

### 3.2 局外：`RunActions::*` 门面

除 `RunFlow::startNewRun` 初始化外，所有局外状态修改不经过战斗 `ActionManager`，统一由 [RunActions.h](../src/action/RunActions.h) 同步写回 `RunState`（便于遗物单点拦截）：

- **基础写入口**：
  - 金币：`gainGold`（经 `AbstractRelic::modifyGoldGain`）· `spendGold`（商店消费语义，余额不足返回 `false` 不扣款，为未来 Maw Bank 留单点拦截）· `loseGold`（事件丢钱/付费，不触发商店消费语义）。
  - 牌组：`addCardToMasterDeck` · `removeCardFromMasterDeck`（触发 `onRemoveFromMasterDeck`）· `upgradeCardInMasterDeck`。
  - 药水：`getMaxPotionSlots` · `obtainPotion`（校验槽位上限）。
  - 生命：`healOutOfCombat` · `loseHpOutOfCombat`（归零时置 `RUN_OVER` 与 `isVictory = false`）· `increaseMaxHp` · `decreaseMaxHp`。
  - 遗物与清理：`grantRelic` · `clearTransientContexts`。
- **场景交互**：奖励（`claimGold` / `claimRelic` / `pickRewardCard` / `leaveReward`）、宝箱（`openChest` / `leaveTreasure`）、商店（`buyShopCard` / `buyShopRelic` / `buyShopPotion` / `buyShopCardRemoval` / `leaveShop`）、篝火（`getUpgradeableDeckIndices` / `restHeal` / `restUpgradeCard`）、局外选牌（`openDeckSelect` / `completeDeckSelect` / `cancelDeckSelect`，`REMOVE`/`TRANSFORM` 倒序处理索引防偏移）。

## 4. 数据驱动管线

```text
data/*.json
   │  (cards / powers / relics / potions / monsters / encounters / events / shrines / characters / ascension / economy)
   ▼
tools/gen_data.py (+ tools/gen_data_lib/)
   │  校验 + 生成 + 计算 canonical SHA-256
   ▼
src/generated/
   ├── DataSchema.gen.h        # kDataSchemaHash（绑定 .pt 模型权重与词表）
   ├── *Data.gen.h             # 枚举 ID、静态定义表与 Asc0–20 展开表 / EconomyConfig
   ├── *Factory.gen.cpp        # createCard / createPower / createRelic / createPotion / createMonster / createEvent
   └── vocab.json              # ID → num_id 映射表与 schema_hash（供 Python RL 侧消费）
```

校验规则（由 [gen_data.py](../tools/gen_data.py) 与 [common.py](../tools/gen_data_lib/common.py) 强制执行）：

- 每个 JSON 根必须是对象且包含必填字段；同一类别内 `num_id` 为唯一正整数、`id` 唯一。
- `ascension.json` 必须含 `asc0`，层级键限定 `asc0`–`asc20`，展开为定长 `std::array<AscensionConfig, 21>`。
- 交叉引用校验：遭遇引用怪物 ID、角色 `starting_deck` 引用卡牌 ID、`starting_relic` 引用遗物 ID。
- 实现文件存在性校验：每条 `powers`/`relics`/`potions`/`cards`/`monsters`/`events` 必须在 `src/` 对应目录存在同名 `<PascalCase>.cpp`。
- `--check` 逐文件比对 `src/generated/` 产物，不一致则非零退出；`CMakeLists.txt` 在检测到 Python3 时默认执行 `check_data ALL`。
- 禁止手改 `src/generated/`；`kDataSchemaHash` 基于各类别 `(num_id, id, pool/color/act)` 计算，改动数值 ID 或增删条目会使旧权重校验值变化。

## 5. 横切机制与关键铁律

### 5.1 确定性 RNG 隔离

[RandomManager.h](../src/core/RandomManager.h) 维护 13 路独立 `std::mt19937` 流（`monsterRng`、`mapRng`、`eventRng`、`merchantRng`、`cardRng`、`treasureRng`、`relicRng`、`potionRng`、`monsterHpRng`、`aiRng`、`shuffleRng`、`cardRandomRng`、`miscRng`）。

- 严禁使用全局随机数。
- `MapGenerator` 将 `seed == 0` 视作随机设备种子，因此 `RunFlow::startNewRun` 将 `0` 归一化为 `1u`。
- 每次进入战斗，`RunFlow::startEncounterCombat` 按 `runSeed + currentFloor` 派生独立楼层 `RandomManager`，确保战斗内随机消耗不污染局外流。

### 5.2 EventBus 与四阶段伤害管线

- [EventBus.h](../src/event/EventBus.h) 使用 Erase-Remove Idiom：回调返回 `false` 自动注销，配合 `weak_ptr` 防止悬垂监听；`GameEngine::startNewRun` 会调用 `clear()` 避免跨局残留。
- `EventBus` 回调**不得直接修改 `RunPhase`**。
- 伤害管线按四阶段修饰，并由 Query 表单（[Queries.h](../src/core/Queries.h)）解耦遗物/Power 协同规则：
  `base → atDamageGive → atDamageReceive → atDamageFinalGive → atDamageFinalReceive → 护甲结算 → onActualHpLoss → loseHp / modifyHpLoss`。

### 5.3 核心铁律速查

| 铁律 | 约束 |
| --- | --- |
| 状态容器纯数据 | `RunState` / `CombatState` 不含业务逻辑 |
| 双状态机边界 | `RunPhase` 跳转归 `RunFlow` / `RunActions`；`EventBus` 与 `AbstractEvent` 不直接改 `phase` |
| 单写入口 | 局内走 `AbstractAction` 队列，局外走 `RunActions::*` |
| `CombatFlow` 解耦 | 不引用任何具体 Action 头文件，只推进阶段、发布事件、调用执行器 |
| 生命周期安全 | 禁 raw `new`/`delete`；`Intent::target` 用 `weak_ptr`；`LambdaAction` 禁 `[&]` 捕获 |
| 零全局 RNG | 统一走 `RunState::rng` / `CombatState::combatRng` 对应流 |
| 单一数据真源 | 改资产必走 `data/*.json` + `tools/gen_data.py`，禁止手改 `src/generated/` |
