#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class ShockwaveCard final : public CloneableCard<ShockwaveCard> {
public:
    ShockwaveCard() : CloneableCard(CardId::SHOCKWAVE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (const auto& m : combat.monsters) {
            if (!m->isDead()) {
                engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    combat.player, m, createPower(PowerId::WEAK, stats().magic)));
                engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    combat.player, m, createPower(PowerId::VULNERABLE, stats().magic)));
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_SHOCKWAVE() {
    return std::make_shared<ShockwaveCard>();
}
