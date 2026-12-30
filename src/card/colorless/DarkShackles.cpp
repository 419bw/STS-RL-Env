#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DarkShacklesCard final : public CloneableCard<DarkShacklesCard> {
public:
    DarkShacklesCard() : CloneableCard(CardId::DARK_SHACKLES) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        int amt = stats().magic;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, target, createPower(PowerId::STRENGTH, -amt)));
        // 对齐原版 DarkShackles：目标已有人工制品时不再挂 GainStrength，防止减力被挡但仍白加永久力量
        if (target && !target->getPower(PowerId::ARTIFACT)) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                combat.player, target, createPower(PowerId::GAIN_STRENGTH, amt)));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_DARK_SHACKLES() {
    return std::make_shared<DarkShacklesCard>();
}
