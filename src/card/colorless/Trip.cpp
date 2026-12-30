#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class TripCard final : public CloneableCard<TripCard> {
public:
    TripCard() : CloneableCard(CardId::TRIP) {}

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
                        combat.player, monster, createPower(PowerId::VULNERABLE, stats().magic)));
                }
            }
        } else {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                combat.player, target, createPower(PowerId::VULNERABLE, stats().magic)));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_TRIP() {
    return std::make_shared<TripCard>();
}
