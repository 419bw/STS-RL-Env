#include "PlayerActions.h"
#include "src/gamestate/GameState.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/card/AbstractCard.h"
#include "src/potion/AbstractPotion.h"
#include "src/core/Queries.h"
#include "src/utils/Logger.h"
#include <algorithm>
#include <iostream>
#include <random>

// ==========================================
// 玩家动作实现
//
// 状态机拦截：
// - playCard: 只在 PLAYING_CARD 阶段可用
// - chooseCard/chooseCards: 只在 WAITING_FOR_CARD_SELECTION 阶段可用
//
// 铁律：所有动作执行后调用 ActionManager::executeUntilBlocked
// ==========================================

bool PlayerActions::playCard(GameEngine& engine, CombatFlow& flow,
                              std::shared_ptr<AbstractCard> card,
                              std::shared_ptr<Character> target) {
    if (!engine.combatState) return false;

    auto& state = *engine.combatState;

    // ★ 真正的安全锁：系统是不是在自由出牌状态？
    if (state.currentPhase != StatePhase::PLAYING_CARD) {
        STS_LOG(state, "[警告] 系统正在等待你做出选择，无法打出新牌！\n");
        return false;
    }

    // CardTarget 校验路由
    switch (card->targetType) {
        case CardTarget::ENEMY:
            if (!target || target->isDead()) {
                STS_LOG(state, "[警告] " << card->id << " 需要指定一个存活的敌人目标！\n");
                return false;
            }
            if (target == state.player) {
                STS_LOG(state, "[安全拦截] " << card->id << " 是 ENEMY 类型，不能以玩家为目标！\n");
                return false;
            }
            break;
        case CardTarget::ALL_ENEMY:
            target = nullptr;
            break;
        case CardTarget::SELF:
            target = state.player;
            break;
        case CardTarget::NONE:
            target = nullptr;
            break;
        case CardTarget::RANDOM:
            STS_LOG(state, "[架构规范] " << card->id << " 使用 RANDOM 目标，"
                "随机逻辑需在卡牌 use() 内部通过 RandomDamageAction 或 LambdaAction 实现\n");
            target = nullptr;
            break;
        default:
            STS_LOG(state, "[错误] 未知 CardTarget 类型！\n");
            return false;
    }

    if (!card->canUse(engine, target)) {
        return false;
    }

    CanPlayCardQuery canPlayQuery{state.player.get(), card.get(), target.get(), true};
    state.player->processQuery(canPlayQuery);
    if (!canPlayQuery.canPlay) {
        return false;
    }

    CardCostQuery costQuery{state.player.get(), card.get(), card->getEffectiveCost()};
    state.player->processQuery(costQuery);
    int effectiveCost = costQuery.cost;

    if (effectiveCost != -1 && !state.player->hasEnoughEnergy(effectiveCost)) {
        STS_LOG(state, "[系统拦截] 费用不足，无法打出 " << card->id << "!\n");
        return false;
    }

    // ==========================================
    // 步骤 1：扣除费用
    // ==========================================
    if (effectiveCost == -1) {
        // X 费牌：消耗所有能量
        card->energyOnUse = state.player->getEnergy();
        state.player->spendEnergy(-1);  // -1 表示消耗所有
    } else {
        state.player->spendEnergy(effectiveCost);
    }

    // ==========================================
    // 步骤 2：进入滞留区
    // 将该卡牌从 state.hand 移除，并 push_back 进入 state.limbo
    // 防止洗牌时被错误洗回抽牌堆
    // ==========================================
    auto it = std::find(state.hand.begin(), state.hand.end(), card);
    if (it != state.hand.end()) {
        state.hand.erase(it);
    }
    state.limbo.push_back(card);

    // ==========================================
    // 步骤 3：效果排队
    // 调用 card->use(state, target)，将卡牌自身产生的业务动作推入队列
    // ==========================================
    engine.eventBus.publish(EventType::ON_CARD_PLAYING, engine, card.get());

    card->use(engine, target);
    engine.eventBus.publish(EventType::ON_CARD_PLAYED, engine, card.get());

    // ==========================================
    // 步骤 4：善后排队
    // 在队列尾部追加善后动作：UseCardAction
    // 负责将卡牌从 limbo 移入最终归宿
    // ==========================================
    engine.actionManager.addAction(std::make_unique<UseCardAction>(card));

    // ==========================================
    // 步骤 5：通电执行
    // 调用 ActionManager::executeUntilBlocked，瞬间清算所有队列
    // ==========================================
    engine.actionManager.executeUntilBlocked(engine, flow);

    return true;
}

// ==========================================
// chooseCard 实现（兼容接口）
//
// 单张选牌，内部调用 chooseCards
// ==========================================
void PlayerActions::chooseCard(GameEngine& engine, CombatFlow& flow, int choiceIndex) {
    chooseCards(engine, flow, {choiceIndex});
}

// ==========================================
// chooseCards 实现（批量接口）
//
// 智能路由：根据 Purpose，批量推入物理结算 Action
// 倒序推入队列，保证原本的先后顺序
// ==========================================
void PlayerActions::chooseCards(GameEngine& engine, CombatFlow& flow, const std::vector<int>& choiceIndices) {
    if (!engine.combatState) return;

    auto& state = *engine.combatState;

    if (state.currentPhase != StatePhase::WAITING_FOR_CARD_SELECTION) {
        return;  // 防御性编程：没让你选牌你别瞎选
    }

    // 检查选牌上下文是否存在
    if (!state.selectionCtx.has_value()) {
        STS_LOG(state, "[警告] 没有有效的选牌上下文！\n");
        return;
    }

    auto& ctx = state.selectionCtx.value();

    // 安全校验：AI 传来的数量合不合法？
    int chosenCount = static_cast<int>(choiceIndices.size());
    if (chosenCount < ctx.minSelection || chosenCount > ctx.maxSelection) {
        STS_LOG(state, "[警告] 选择的数量不合法！要求: " << ctx.minSelection
                  << "-" << ctx.maxSelection << "，实际: " << chosenCount << "\n");
        return;
    }

    // 校验索引有效性
    for (int idx : choiceIndices) {
        if (idx < 0 || idx >= static_cast<int>(ctx.choices.size())) {
            STS_LOG(state, "[警告] 无效的选牌索引: " << idx << "\n");
            return;
        }
    }

    // ★ 批量路由：遍历 AI 选出的所有牌，倒序推入队列！
    // 为什么要倒序推入？因为 push_front 是插在队头，倒序插才能保证原本的先后顺序！
    for (auto it = choiceIndices.rbegin(); it != choiceIndices.rend(); ++it) {
        auto selectedCard = ctx.choices[*it];

        switch (ctx.purpose) {
            case SelectionPurpose::EXHAUST_FROM_HAND:
                engine.actionManager.addActionToFront(std::make_unique<SpecificCardExhaustAction>(selectedCard));
                break;
            case SelectionPurpose::MOVE_TO_HAND:
                engine.actionManager.addActionToFront(std::make_unique<MoveCardToHandAction>(selectedCard));
                break;
            case SelectionPurpose::DISCARD_FROM_HAND:
                engine.actionManager.addActionToFront(std::make_unique<SpecificCardDiscardAction>(selectedCard));
                break;
            case SelectionPurpose::UPGRADE_IN_HAND:
                engine.actionManager.addActionToFront(std::make_unique<UpgradeCardAction>(selectedCard));
                break;
            case SelectionPurpose::PUT_ON_TOP_OF_DRAW:
                engine.actionManager.addActionToFront(std::make_unique<MoveCardToTopOfDrawAction>(selectedCard));
                break;
        }
    }

    // 输出选牌日志
    STS_LOG(state, "[选牌完成] 你选择了 " << chosenCount << " 张牌: ");
    for (int i = 0; i < chosenCount; ++i) {
        STS_LOG(state, ctx.choices[choiceIndices[i]]->id);
        if (i < chosenCount - 1) STS_LOG(state, ", ");
    }
    STS_LOG(state, "\n");

    // 善后：清空选项，解除冻结
    state.selectionCtx = std::nullopt;
    state.currentPhase = StatePhase::PLAYING_CARD;

    // 唤醒引擎，继续光速推演！
    engine.actionManager.executeUntilBlocked(engine, flow);
}

void PlayerActions::endTurn(GameEngine& engine, CombatFlow& flow) {
    if (!engine.combatState) return;

    auto& state = *engine.combatState;

    if (flow.getCurrentPhase() == BattlePhase::PLAYER_ACTION &&
        state.currentPhase == StatePhase::PLAYING_CARD &&
        engine.actionManager.isQueueEmpty()) {
        STS_LOG(state, "[外部输入] -> 玩家点击了【结束回合】\n");
        flow.setPhase(BattlePhase::PLAYER_TURN_END);
    } else {
        STS_LOG(state, "[警告] 当前状态不允许结束回合，或动作尚未结算完毕！\n");
    }
}

bool PlayerActions::usePotion(GameEngine& engine, CombatFlow& flow, std::shared_ptr<AbstractPotion> potion, std::shared_ptr<Character> target) {
    if (!engine.combatState) return false;

    auto& state = *engine.combatState;

    if (state.currentPhase != StatePhase::PLAYING_CARD) {
        STS_LOG(state, "[警告] 系统正在等待你做出选择，无法使用药水！\n");
        return false;
    }

    if (!state.isPlayerTurn) {
        STS_LOG(state, "[警告] 当前不是玩家回合，无法使用药水！\n");
        return false;
    }

    // 药水消耗：直接全局删除
    auto it = std::find(engine.runState->potions.begin(), engine.runState->potions.end(), potion);
    if (it == engine.runState->potions.end()) {
        STS_LOG(state, "[警告] 未找到该药水！\n");
        return false;
    }

    switch (potion->targetType) {
        case PotionTarget::ENEMY:
            if (!target || target->isDead()) {
                STS_LOG(state, "[警告] " << potion->id << " 需要指定一个存活的敌人目标！\n");
                return false;
            }
            if (target == state.player) {
                STS_LOG(state, "[安全拦截] " << potion->id << " 是 ENEMY 类型，不能以玩家为目标！\n");
                return false;
            }
            break;
        case PotionTarget::ALL_ENEMY:
            target = nullptr;
            break;
        case PotionTarget::SELF:
            target = state.player;
            break;
        case PotionTarget::NONE:
            target = nullptr;
            break;
        default:
            STS_LOG(state, "[错误] 未知 PotionTarget 类型！\n");
            return false;
    }

    STS_LOG(state, "[玩家动作] 使用药水: " << potion->id << "\n");

    engine.eventBus.publish(EventType::ON_POTION_USED, engine, potion.get());

    potion->use(engine, target);

    // 全局删除药水
    engine.runState->potions.erase(it);

    engine.actionManager.executeUntilBlocked(engine, flow);

    return true;
}
