#include "Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/utils/Logger.h"
#include "src/intent/Intent.h"

Monster::Monster(std::string n, int hp, MonsterId id)
    : Character(n, hp), monsterId(id), deathReported(false), brain(nullptr) {}

void Monster::rollIntent(GameEngine& engine) {
    auto& state = *engine.combatState;
    if (brain) {
        Intent oldIntent = currentIntent;
        currentIntent = brain->decide(state, this);
        if (!currentIntent.target.lock()) {
            currentIntent.target = state.player;
        }
        STS_LOG(state, "    [" << name << "] 刷新意图: " << Intent_DebugString(currentIntent) << "\n");
    }
}

void Monster::setBrain(IntentBrainPtr b) {
    brain = b;
}

Intent Monster::getVisibleIntent(const CombatState& combat) const {
    Intent intent = currentIntent;
    if (combat.player && !combat.player->canSeeEnemyIntents()) {
        intent.type = IntentType::UNKNOWN;
        intent.visible = false;
        intent.base_damage = -1;
        STS_LOG(combat, "    [" << name << "] 意图被遮挡，显示为 UNKNOWN\n");
    } else {
        intent.visible = true;
    }
    return intent;
}

void Monster::takeTurn(GameEngine& engine) {
    auto& state = *engine.combatState;
    STS_LOG(state, "    [" << name << "] 开始回合，意图: " << Intent_DebugString(currentIntent) << "\n");

    if (hasAttack(currentIntent.type)) {
        auto targetPtr = currentIntent.target.lock();
        if (!targetPtr || targetPtr->isDead()) {
            STS_LOG(state, "    [" << name << "] 攻击意图但目标为空或已死亡，跳过攻击\n");
        } else {
            STS_LOG(state, "    [" << name << "] 攻击 " << targetPtr->name
                << " x" << currentIntent.hit_count << " (伤害:" << currentIntent.base_damage << ")\n");
            for (int i = 0; i < currentIntent.hit_count; ++i) {
                engine.actionManager.addAction(std::make_unique<DamageAction>(
                    shared_from_this(),
                    targetPtr,
                    currentIntent.base_damage));
            }
        }
    }

    if (hasDefend(currentIntent.type)) {
        STS_LOG(state, "    [" << name << "] 防御，获得护盾: " << currentIntent.effect_value << "\n");
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            shared_from_this(),
            currentIntent.effect_value));
    }

    if (hasSpecial(currentIntent.type)) {
        STS_LOG(state, "    [" << name << "] 执行特殊意图: "
            << intentTypeToString(currentIntent.type) << "\n");
        this->executeSpecialIntent(engine);
    }
}
