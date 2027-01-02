#include "PlayerActions.h"
#include "src/gamestate/GameState.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/action/LambdaAction.h"
#include "src/card/AbstractCard.h"
#include "src/potion/AbstractPotion.h"
#include "src/system/DeckSystem.h"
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

    if (!canPlayCard(engine, card, target)) {
        return false;
    }

    int baseCost = card->freeToPlayOnce ? 0 : card->resolveBaseCost(state);
    CardCostQuery costQuery{state.player.get(), card.get(), baseCost};
    state.player->processQuery(costQuery);
    int effectiveCost = costQuery.cost;

    if (effectiveCost != -1 && !state.player->hasEnoughEnergy(effectiveCost)) {
        STS_LOG(state, "[系统拦截] 费用不足，无法打出 " << card->id << "!\n");
        return false;
    }

    auto it = std::find(state.hand.begin(), state.hand.end(), card);
    if (it != state.hand.end()) {
        state.hand.erase(it);
    }
    state.limbo.push_back(card);

    CardPlayOptions opts;
    opts.freeToPlay = false;
    opts.recheckLegality = false;
    opts.resolvedCost = effectiveCost;
    opts.afterPlay = CardAfterPlay::NORMAL;
    engine.actionManager.addAction(std::make_unique<PlayCardAction>(card, target, opts));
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

    // 校验索引有效性及去重（防止同一张牌被重复结算）
    for (size_t i = 0; i < choiceIndices.size(); ++i) {
        int idx = choiceIndices[i];
        if (idx < 0 || idx >= static_cast<int>(ctx.choices.size())) {
            STS_LOG(state, "[警告] 无效的选牌索引: " << idx << "\n");
            return;
        }
        for (size_t j = 0; j < i; ++j) {
            if (choiceIndices[j] == idx) {
                STS_LOG(state, "[警告] 重复的选牌索引: " << idx << "\n");
                return;
            }
        }
    }

    // ★ 批量路由：遍历 AI 选出的所有牌，倒序推入队列！
    // 为什么要倒序推入？因为 push_front 是插在队头，倒序插才能保证原本的先后顺序！
    if (ctx.purpose == SelectionPurpose::DISCARD_AND_DRAW && chosenCount > 0) {
        engine.actionManager.addActionToFront(std::make_unique<DrawCardsAction>(chosenCount));
    }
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
            case SelectionPurpose::DISCARD_AND_DRAW:
                engine.actionManager.addActionToFront(std::make_unique<SpecificCardDiscardAction>(selectedCard));
                break;
            case SelectionPurpose::UPGRADE_IN_HAND:
                engine.actionManager.addActionToFront(std::make_unique<UpgradeCardAction>(selectedCard));
                break;
            case SelectionPurpose::PUT_ON_TOP_OF_DRAW:
                engine.actionManager.addActionToFront(std::make_unique<MoveCardToTopOfDrawAction>(selectedCard));
                break;
            case SelectionPurpose::DUPLICATE_TO_HAND:
                engine.actionManager.addActionToFront(std::make_unique<MakeTempCardAction>(
                    selectedCard->clone(), PileType::HAND, ctx.param));
                break;
            case SelectionPurpose::PUT_ON_BOTTOM_OF_DRAW_FREE:
                if (selectedCard->cost > 0) {
                    selectedCard->freeToPlayOnce = true;
                }
                engine.actionManager.addActionToFront(LambdaAction::make(
                    state.player, [selectedCard](GameEngine& eng, Character*) {
                        DeckSystem::moveToBottomOfDraw(eng, selectedCard);
                    }));
                break;
            case SelectionPurpose::ADD_DISCOVERY_TO_HAND:
                selectedCard->setCostForTurn(0);
                engine.actionManager.addActionToFront(std::make_unique<MakeTempCardAction>(
                    selectedCard, PileType::HAND, 1));
                break;
            case SelectionPurpose::MOVE_TO_HAND_FREE:
                selectedCard->setCostForTurn(0);
                engine.actionManager.addActionToFront(std::make_unique<MoveCardToHandAction>(selectedCard));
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
    // 局内饮用入口；局外饮用（BloodPotion / FruitJuice）走 RunActions::usePotionOutOfCombat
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

    if (!potion->canUse(engine)) {
        STS_LOG(state, "[警告] 当前无法使用该药水: " << potion->id << "\n");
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

    // 先移除药水再触发回调/效果，避免订阅者或药水修改 potions 导致迭代器悬垂（potion 由按值 shared_ptr 保活）
    engine.runState->potions.erase(it);

    engine.eventBus.publish(EventType::ON_POTION_USED, engine, potion.get());

    potion->use(engine, target);

    engine.actionManager.executeUntilBlocked(engine, flow);

    return true;
}
