#pragma once

#include <optional>
#include "src/generated/EncounterData.gen.h"
#include "src/generated/EventData.gen.h"
#include "src/state/RunState.h"

class GameEngine;

// 事件动作结果：保持 RunPhase 跳转权只在流程/动作层手里
struct EventOutcome {
    RunPhase nextPhase = RunPhase::EVENT;
    std::optional<EncounterId> startCombatEncounter = std::nullopt;
    std::optional<RewardContext> eventReward = std::nullopt;
};

// 单体事件基类（对称 AbstractPower / AbstractRelic / AbstractPotion）
class AbstractEvent {
public:
    EventId eventId = EventId::NONE;

    explicit AbstractEvent(EventId id) : eventId(id) {}
    virtual ~AbstractEvent() = default;

    // 初始化 ctx（随机参数、初始选项等）
    virtual void onEnter(RunState& run, EventContext& ctx) = 0;

    // 执行选项并返回下一步去向（不得直接修改 run.phase）
    virtual EventOutcome chooseOption(GameEngine& engine, int optionIndex) = 0;

    // 从 DECK_SELECT 返回 RunPhase::EVENT 时收尾（selectedCard 为本次选中的卡牌，生命周期覆盖本次回调）
    virtual EventOutcome onDeckSelectReturned(GameEngine& engine, const AbstractCard* selectedCard = nullptr);
};
