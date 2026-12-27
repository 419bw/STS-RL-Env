#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/utils/Logger.h"

class ShurikenCard final : public CloneableCard<ShurikenCard> {
public:
    ShurikenCard() : CloneableCard(CardId::SHURIKEN) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        STS_LOG(combat, "打出了 飞剑回旋镖!\n");
        int dmg = stats().damage;
        int hits = stats().magic;
        for (int i = 0; i < hits; ++i) {
            engine.actionManager.addAction(std::make_unique<RandomDamageAction>(
                combat.player, dmg, DamageType::ATTACK));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_SHURIKEN() {
    return std::make_shared<ShurikenCard>();
}
