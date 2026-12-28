#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class UppercutCard final : public CloneableCard<UppercutCard> {
public:
    UppercutCard() : CloneableCard(CardId::UPPERCUT) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        if (!target) return;
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, target, createPower(PowerId::WEAK, stats().magic)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, target, createPower(PowerId::VULNERABLE, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_UPPERCUT() {
    return std::make_shared<UppercutCard>();
}
