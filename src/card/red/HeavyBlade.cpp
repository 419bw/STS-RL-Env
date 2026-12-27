#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class HeavyBladeCard final : public CloneableCard<HeavyBladeCard> {
public:
    HeavyBladeCard() : CloneableCard(CardId::HEAVY_BLADE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        int extraStr = 0;
        if (auto str = combat.player->getPower(PowerId::STRENGTH)) {
            extraStr = str->getAmount() * (stats().magic - 1);
        }
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage + extraStr, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_HEAVY_BLADE() {
    return std::make_shared<HeavyBladeCard>();
}
