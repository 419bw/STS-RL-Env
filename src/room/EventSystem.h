#pragma once

#include "src/generated/EventData.gen.h"
#include "src/room/AbstractEvent.h"
#include "src/state/RunState.h"

class GameEngine;

namespace EventSystem {

// 填充指定 Act 的未遇事件与通用神龛队列（走 rng.eventRng）
void populateAct1Events(RunState& run);
// 整局仅调用一次：填充跨幕一次性事件池 specialOneTimeEventList（走 rng.eventRng）
void populateSpecialEvents(RunState& run);

// 掷 ? 房结果：返回 MONSTER / MERCHANT / TREASURE / UNKNOWN（UNKNOWN 表示进事件）
NodeType rollUnknownRoom(RunState& run);

// 从 eventList / shrineList + specialOneTimeEventList 不重复抽取事件 ID（按 economy.json 神龛概率，空池回退）
bool canSpawn(const EventDef& def, const RunState& run);
EventId drawNextEvent(RunState& run);

// 进入事件并初始化 RunState::eventCtx 与初始选项
void enterEvent(GameEngine& engine, EventId id);

// 执行事件选项（分发给对应单体事件实现）
std::optional<EventOutcome> chooseOption(GameEngine& engine, int optionIndex);

// 从 DECK_SELECT 返回 RunPhase::EVENT 时收尾
EventOutcome onDeckSelectReturned(GameEngine& engine, const AbstractCard* selectedCard = nullptr);

// 单体事件共用的小工具函数
bool isUnfavorableEvents(const RunState& run);
// 局外同步扣血判死：返回 false 时调用方必须立即早退返回 RUN_OVER，避免死后继续执行后续效果
bool loseHpAndSurvived(GameEngine& engine, int amount);
EventOutcome finishEvent(RunState& run);
EventOutcome startDeckSelect(GameEngine& engine, DeckSelectPurpose purpose);
bool grantRandomUnownedRelic(GameEngine& engine);
bool hasAttackWithMinDamage(const RunState& run, int minDmg);
void upgradeRandomCards(GameEngine& engine, int count);

}  // namespace EventSystem
