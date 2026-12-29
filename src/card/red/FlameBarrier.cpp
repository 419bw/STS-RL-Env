#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class FlameBarrierCard final : public CloneableCard<FlameBarrierCard> {
public:
    FlameBarrierCard() : CloneableCard(CardId::FLAME_BARRIER) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(GainBlockAction::fromCard(player, stats().block));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::FLAME_BARRIER, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_FLAME_BARRIER() {
    return std::make_shared<FlameBarrierCard>();
}
