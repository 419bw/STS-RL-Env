#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"

class ThunderclapCard final : public CloneableCard<ThunderclapCard> {
public:
    ThunderclapCard() : CloneableCard(CardId::THUNDERCLAP) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (auto& monster : combat.monsters) {
            if (!monster->isDead()) {
                engine.actionManager.addAction(std::make_unique<DamageAction>(
                    combat.player, monster, stats().damage, DamageType::ATTACK));
                engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    combat.player, monster, createPower(PowerId::VULNERABLE, stats().magic)));
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_THUNDERCLAP() {
    return std::make_shared<ThunderclapCard>();
}
