#include "src/potion/AbstractPotion.h"
#include "src/action/LambdaAction.h"
#include "src/action/RunActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"

class FruitJuice final : public AbstractPotion {
public:
    FruitJuice() : AbstractPotion(PotionId::FRUIT_JUICE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(LambdaAction::make(player, [](GameEngine&, Character* src) {
            if (src && !src->isDead()) {
                src->increaseMaxHp(kFruitJuiceParams.maxHp);
            }
        }));
    }

    bool canUseOutOfCombat() const override { return true; }

    void useOutOfCombat(GameEngine& engine) override {
        RunActions::increaseMaxHp(engine, kFruitJuiceParams.maxHp);
    }
};

std::shared_ptr<AbstractPotion> makePotion_FRUIT_JUICE() {
    return std::make_shared<FruitJuice>();
}
