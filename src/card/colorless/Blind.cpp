#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class BlindCard final : public CloneableCard<BlindCard> {
public:
    BlindCard() : CloneableCard(CardId::BLIND) {}

    void upgrade() override {
        if (!upgraded) {
            AbstractCard::upgrade();
            targetType = CardTarget::ALL_ENEMY;
        }
    }

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        if (upgraded) {
            for (auto& monster : combat.monsters) {
                if (!monster->isDead()) {
                    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                        combat.player, monster, createPower(PowerId::WEAK, stats().magic)));
                }
            }
        } else {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                combat.player, target, createPower(PowerId::WEAK, stats().magic)));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_BLIND() {
    return std::make_shared<BlindCard>();
}
