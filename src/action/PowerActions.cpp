#include "PowerActions.h"
#include "src/power/AbstractPower.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/core/Queries.h"
#include "src/utils/Logger.h"

ApplyPowerAction::ApplyPowerAction(std::shared_ptr<Character> src,
                                   std::shared_ptr<Character> tgt,
                                   std::shared_ptr<AbstractPower> p)
    : source(src), target(tgt), power(p) {}

bool ApplyPowerAction::update(GameEngine& engine) {
    if (!target->isDead()) {
        PowerApplyQuery query{engine, source.get(), target.get(), power.get(), false};
        target->processQuery(query);
        if (query.cancelled) {
            return true;
        }

        bool isNewPower = target->addPower(power);

        if (isNewPower) {
            if (!engine.combatState->isPlayerTurn &&
                target == engine.combatState->player &&
                power->type == PowerType::DEBUFF) {
                power->setJustApplied(true);
                ENGINE_TRACE("保护罩激活: " << power->name << " 刚挂上，本轮次不掉层");
            } else {
                power->setJustApplied(false);
            }

            STS_LOG(*engine.combatState, "-> 给 " << target->name << " 施加了 " << power->getAmount()
                      << " 层 [" << power->name << "]\n");
            power->onApply(engine);
        } else {
            auto existingPower = target->getPower(power->powerId);
            STS_LOG(*engine.combatState, "-> " << target->name << " 的 [" << power->name
                      << "] 叠加到 " << existingPower->getAmount() << " 层\n");
            if (existingPower->getAmount() == 0) {
                existingPower->onRemove(engine);
                target->removePower(existingPower);
            }
        }
        PowerContext ctx{source.get(), target.get(), power.get()};
        engine.eventBus.publish(EventType::ON_POWER_APPLIED, engine, &ctx);
    }
    return true;
}

ReducePowerAction::ReducePowerAction(std::shared_ptr<Character> t,
                                     std::shared_ptr<AbstractPower> p, int a)
    : target(t), power(p), reduceAmount(a) {}

bool ReducePowerAction::update(GameEngine& engine) {
    if (power && power->getAmount() > 0) {
        power->setAmount(power->getAmount() - reduceAmount);
        STS_LOG(*engine.combatState, "-> " << target->name << " 的 [" << power->name
                  << "] 减少了 " << reduceAmount << " 层，剩余 "
                  << power->getAmount() << " 层。\n");

        if (power->getAmount() <= 0) {
            STS_LOG(*engine.combatState, "-> [" << power->name << "] 已完全消散。\n");
            engine.actionManager.addAction(std::make_unique<RemoveSpecificPowerAction>(target, power));
        }
    }
    return true;
}

RemoveSpecificPowerAction::RemoveSpecificPowerAction(std::shared_ptr<Character> t,
                                                     std::shared_ptr<AbstractPower> p)
    : target(t), power(p) {}

bool RemoveSpecificPowerAction::update(GameEngine& engine) {
    if (power) {
        STS_LOG(*engine.combatState, "-> 强制净化！[" << power->name << "] 被直接从 "
                  << target->name << " 身上移除。\n");

        power->onRemove(engine);
        target->removePower(power);

        ENGINE_TRACE("Power 强制移除: " << power->name << " 已从 " << target->name << " 身上移除");
    }
    return true;
}
