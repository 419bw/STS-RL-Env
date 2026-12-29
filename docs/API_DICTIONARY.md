# STS-RL-Env 扩展开发手册（钩子与门面速查）

本文只记录扩展机制与稳定接口速查，不再手工维护具体卡牌/遗物/药水/Power/怪物/事件明细表。具体资产清单与 ID 映射请直接查看：

- JSON 定义：[../data/](../data/)
- 生成枚举与工厂：[../src/generated/](../src/generated/)
- 数值 ID 词表：[../src/generated/vocab.json](../src/generated/vocab.json)

## 1. 扩展钩子速查

### 1.1 Power（[AbstractPower.h](../src/power/AbstractPower.h)）

| 方法 | 用途 |
| --- | --- |
| `onApply(GameEngine&)` / `onRemove(GameEngine&)` | 挂载/移除时订阅或清理事件 |
| `stackPower(int)` | 同名状态叠加（默认相加并钳制在 `[-999, 999]`） |
| `atDamageGive(float, DamageType)` | 阶段 1：攻击者基础伤害修饰 |
| `atDamageReceive(float, DamageType, Character* source)` | 阶段 2：防御者基础伤害修饰 |
| `atDamageFinalGive(float, DamageType)` | 阶段 3：攻击者最终伤害修饰 |
| `atDamageFinalReceive(float, DamageType)` | 阶段 4：防御者最终伤害修饰 |
| `atBlockGive(float)` / `atBlockFinalGive(float)` | 格挡基础 / 最终修饰 |
| `modifyHpLoss(int) const` | 修改 `HP_LOSS` 直接掉血 |
| `onQuery(<Query>&)` | 处理 7 类查询表单（见第 3 节） |
| `canSeeEnemyIntents() const` | 视野拦截 |

### 1.2 Relic（[AbstractRelic.h](../src/relic/AbstractRelic.h)）

| 方法 | 用途 |
| --- | --- |
| `onEquip(GameEngine&, Character*)` / `onRemove(GameEngine&)` | 装备/移除钩子（订阅或清理 `EventBus`） |
| `atDamageGive` / `atDamageReceive` / `atDamageFinalGive` / `atDamageFinalReceive` | 四阶段伤害修饰 |
| `onActualHpLoss(int hpLoss, DamageType)` | 护甲结算后的实际扣血拦截（如鸟居） |
| `atBlockGive(float)` / `atBlockFinalGive(float)` | 格挡修饰 |
| `modifyHpLoss(int) const` | 直接掉血拦截（如钨合金棍） |
| `modifyGoldGain(int) const` | 局外金币获取拦截（由 `RunActions::gainGold` 调用） |
| `onQuery(<Query>&)` | 处理全部 9 类查询表单（见第 3 节） |
| `canSeeEnemyIntents() const` | 视野拦截（如符文圆顶） |

### 1.3 Card / Potion / Event / Action

| 基类 | 核心虚接口 |
| --- | --- |
| [AbstractCard.h](../src/card/AbstractCard.h) | `use(GameEngine&, std::shared_ptr<Character>)`（纯虚）、`canUse(...)`、`upgrade()`、`onEndOfTurnInHand(...)`、`onRemoveFromMasterDeck(GameEngine&)`、`clone()`（建议继承 `CloneableCard<T>`） |
| [AbstractPotion.h](../src/potion/AbstractPotion.h) | `use(GameEngine&, std::shared_ptr<Character>)`（纯虚） |
| [AbstractEvent.h](../src/room/AbstractEvent.h) | `onEnter(RunState&, EventContext&)`、`chooseOption(GameEngine&, int) -> EventOutcome`、`onDeckSelectReturned(GameEngine&) -> EventOutcome` |
| [AbstractAction.h](../src/action/AbstractAction.h) | `update(GameEngine&) -> bool`（`true` 完成 / `false` 阻塞） |

## 2. EventBus 频道（28 种，[Types.h](../src/core/Types.h)）

接口（[EventBus.h](../src/event/EventBus.h)）：`subscribe(EventType, std::function<bool(GameEngine&, void*)>)`、`publish(EventType, GameEngine&, void* = nullptr)`、`clear()`。回调返回 `false` 自动注销。

| 分类 | 事件枚举值 |
| --- | --- |
| 宏观阶段（10） | `PHASE_BATTLE_START`、`PHASE_ROUND_START`、`PHASE_PLAYER_TURN_START`、`PHASE_PLAYER_ACTION`、`PHASE_PLAYER_TURN_END`、`PHASE_MONSTER_TURN_START`、`PHASE_MONSTER_TURN`、`PHASE_MONSTER_TURN_END`、`PHASE_ROUND_END`、`PHASE_BATTLE_END` |
| 微观战斗（9） | `ON_CARD_PLAYING`、`ON_CARD_PLAYED`、`ON_ATTACK`、`ON_ATTACKED`、`ON_UNBLOCKED_DAMAGE_TAKEN`、`ON_HP_LOST`、`ON_TURN_START`、`ON_TURN_END`、`ON_ROUND_END` |
| 牌库流转（4） | `ON_SHUFFLE`、`ON_CARD_DRAWN`、`ON_CARD_DISCARDED`、`ON_CARD_EXHAUSTED` |
| 药水（1） | `ON_POTION_USED` |
| 扩展战斗（4） | `ON_MONSTER_DEATH`（在 `clearPowers` 前发布）、`ON_BLOCK_GAINED`、`ON_BLOCK_BROKEN`、`ON_POWER_APPLIED` |

事件上下文结构（[Types.h](../src/core/Types.h)）：`DamageInfo`、`DamageContext`、`PowerContext`。

## 3. Query 管道（9 种，[Queries.h](../src/core/Queries.h)）

| 表单结构体 | 关键字段与默认值 | 支持者 |
| --- | --- | --- |
| `VulnerableMultiplierQuery` | `source`, `target`, `multiplier = 1.5f` | Relic |
| `WeakMultiplierQuery` | `source`, `target`, `multiplier = 0.75f` | Relic |
| `BlockDecayQuery` | `target`, `currentBlock`, `nextBlock = 0` | Power / Relic |
| `EnergyRechargeQuery` | `player`, `currentEnergy`, `maxEnergy`, `nextEnergy` | Power / Relic |
| `CanPlayCardQuery` | `player`, `card`, `target`, `canPlay = true` | Power / Relic |
| `CardCostQuery` | `player`, `card`, `cost` | Power / Relic |
| `CanDrawQuery` | `player`, `canDraw = true` | Power / Relic |
| `HealAmountQuery` | `target`, `amount` | Power / Relic |
| `PowerApplyQuery` | `engine`, `source`, `target`, `power`, `cancelled = false` | Power / Relic |

## 4. 门面表

### 4.1 RunActions（局外写入口，[RunActions.h](../src/action/RunActions.h)）

| 分组 | 方法签名 |
| --- | --- |
| 基础写入口 | `gainGold(engine, amount)` · `spendGold(engine, amount) -> bool`（商店消费）· `loseGold(engine, amount) -> int`（事件丢钱）· `addCardToMasterDeck(engine, card)` · `removeCardFromMasterDeck(engine, deckIndex)` · `upgradeCardInMasterDeck(engine, deckIndex) -> bool` · `getMaxPotionSlots(runState) -> int` · `obtainPotion(engine, potion) -> bool` · `healOutOfCombat(engine, amount) -> int` · `loseHpOutOfCombat(engine, amount) -> int` · `increaseMaxHp(engine, amount)` · `decreaseMaxHp(engine, amount)` · `grantRelic(engine, relic) -> bool` · `clearTransientContexts(run)` |
| `REWARD` | `claimGold(engine)` · `claimRelic(engine)` · `pickRewardCard(engine, index)`（`-1` 跳过）· `leaveReward(engine)` |
| `TREASURE` | `openChest(engine)` · `leaveTreasure(engine)` |
| `SHOP` | `buyShopCard(engine, index)` · `buyShopRelic(engine, index)` · `buyShopPotion(engine, index)` · `buyShopCardRemoval(engine)` · `leaveShop(engine)` |
| `REST` | `getUpgradeableDeckIndices(runState)` · `restHeal(engine)` · `restUpgradeCard(engine, deckIndex)` |
| `DECK_SELECT` | `openDeckSelect(engine, purpose, returnPhase, minSel=1, maxSel=1)` · `completeDeckSelect(engine, choiceIndices)` · `cancelDeckSelect(engine)` |

### 4.2 PlayerActions（局内外部操作，[PlayerActions.h](../src/action/PlayerActions.h)）

| 方法 | 说明 |
| --- | --- |
| `playCard(engine, flow, card, target) -> bool` | 仅 `PLAYING_CARD`；完成目标校验、`CanPlayCardQuery`、`CardCostQuery` 后入队 `PlayCardAction` 并推进 |
| `chooseCard(engine, flow, choiceIndex)` | 仅 `WAITING_FOR_CARD_SELECTION`；转发至 `chooseCards` |
| `chooseCards(engine, flow, choiceIndices)` | 倒序 `addActionToFront` 保持选择顺序，清理 `selectionCtx` 并恢复 `PLAYING_CARD` |
| `endTurn(engine, flow)` | 需处于 `PLAYER_ACTION` + `PLAYING_CARD` 且队列为空 |
| `usePotion(engine, flow, potion, target=nullptr) -> bool` | 仅 `PLAYING_CARD && isPlayerTurn`；校验后**先 `erase`** 再发布 `ON_POTION_USED` → `potion->use` → `executeUntilBlocked` |

### 4.3 ActionManager 与原子动作索引

- `ActionManager`（[ActionManager.h](../src/action/ActionManager.h)）：`addAction`、`addActionToFront`、`runAsFrontBatch(fn)`、`isQueueEmpty`、`executeUntilBlocked(engine, flow)`（`MAX_LOOPS = 1000`）。
- 原子动作分头存放（[Actions.h](../src/action/Actions.h) 仅作聚合，新代码建议按需 include）：
  - `CardPlayActions.h`：`PlayCard` / `PlayTopCard` / `UseCard` / `RequestCardSelection`
  - `CombatActions.h`：`Damage` / `RandomDamage` / `LoseHp` / `GainBlock` / `GainBlockRandomMonster` / `Heal` / `ClearBlock` / `RechargeEnergy` / `GainEnergy`
  - `DeckActions.h`：`DrawCards` / `ShuffleDiscardIntoDraw` / `EndOfTurnHand` / `DiscardHand` / `MoveCardToHand` / `MoveCardToTopOfDraw` / `SpecificCardDiscard` / `SpecificCardExhaust` / `MakeTempCard` / `UpgradeCard`
  - `PowerActions.h`：`ApplyPower` / `ReducePower` / `RemoveSpecificPower`
  - `TurnActions.h`：`Dummy` / `ResetAllBrains` / `RollAllMonsterIntents` / `MonsterTakeTurn` / `SplitMonster` / `Escape`
  - `LambdaAction.h`：`LambdaAction::make(weak_ptr<Character>, fn)`（禁 `[&]` 捕获）

## 5. 核心枚举速查

| 枚举 | 枚举值 |
| --- | --- |
| `RunPhase` | `MAP`, `COMBAT`, `REWARD`, `REST`, `TREASURE`, `SHOP`, `EVENT`, `DECK_SELECT`, `RUN_OVER` |
| `BattlePhase` | `BATTLE_START`, `ROUND_START`, `PLAYER_TURN_START`, `PLAYER_ACTION`, `PLAYER_TURN_END`, `MONSTER_TURN_START`, `MONSTER_TURN`, `MONSTER_TURN_END`, `ROUND_END`, `BATTLE_END` |
| `StatePhase` | `BATTLE_START`, `ROUND_START`, `PLAYER_TURN_START`, `PLAYING_CARD`, `PLAYER_TURN_END`, `WAITING_FOR_CARD_SELECTION`, `MONSTER_TURN_START`, `MONSTER_TURN`, `MONSTER_TURN_END`, `ROUND_END`, `BATTLE_END` |
| `CardType` | `ATTACK`, `SKILL`, `POWER`, `STATUS`, `CURSE` |
| `CardTarget` | `ENEMY`, `ALL_ENEMY`, `SELF`, `NONE`, `RANDOM` |
| `PotionTarget` | `ENEMY`, `ALL_ENEMY`, `SELF`, `NONE` |
| `DamageType` | `ATTACK`, `THORNS`, `HP_LOSS` |
| `PowerType` | `BUFF`, `DEBUFF` |
| `SelectionPurpose` | `EXHAUST_FROM_HAND`, `MOVE_TO_HAND`, `DISCARD_FROM_HAND`, `UPGRADE_IN_HAND`, `PUT_ON_TOP_OF_DRAW` |
| `DeckSelectPurpose` | `UPGRADE`, `REMOVE`, `TRANSFORM` |
| `PileType` | `HAND`, `DRAW_PILE`, `DISCARD_PILE`, `EXHAUST_PILE`, `LIMBO` |
| `ChestSize` | `SMALL`, `MEDIUM`, `LARGE` |
| `IntentType` | `ATTACK`, `DEFEND`, `BUFF`, `DEBUFF`, `ATTACK_DEFEND`, `ATTACK_DEBUFF`, `UNKNOWN` |

## 6. 工厂函数入口

统一由 `tools/gen_data.py` 生成实现，调用头文件即可：

- `createCard(CardId)` → [src/card/Cards.h](../src/card/Cards.h)
- `createPower(PowerId, int amount)` → [src/power/Powers.h](../src/power/Powers.h)
- `createRelic(RelicId)` → [src/relic/Relics.h](../src/relic/Relics.h)
- `createPotion(PotionId)` → [src/potion/Potions.h](../src/potion/Potions.h)
- `createMonster(MonsterId, int ascensionLevel = 0)` → [src/character/Monsters.h](../src/character/Monsters.h)
- `createEvent(EventId)` → [src/room/Events.h](../src/room/Events.h)
