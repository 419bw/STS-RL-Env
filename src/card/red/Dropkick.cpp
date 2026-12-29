#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"

class DropkickCard final : public CloneableCard<DropkickCard> {
public:
    DropkickCard() : CloneableCard(CardId::DROPKICK) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto player = engine.combatState->player;
        bool hadVulnerable = target->getPower(PowerId::VULNERABLE) != nullptr;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            player, target, stats().damage, DamageType::ATTACK));
        if (hadVulnerable) {
            engine.actionManager.addAction(std::make_unique<GainEnergyAction>(player, 1));
            engine.actionManager.addAction(std::make_unique<DrawCardsAction>(1));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_DROPKICK() {
    return std::make_shared<DropkickCard>();
}
