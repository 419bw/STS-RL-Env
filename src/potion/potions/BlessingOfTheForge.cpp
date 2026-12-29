#include "src/potion/AbstractPotion.h"
#include "src/action/DeckActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"

class BlessingOfTheForge final : public AbstractPotion {
public:
    BlessingOfTheForge() : AbstractPotion(PotionId::BLESSING_OF_THE_FORGE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        for (const auto& c : engine.combatState->hand) {
            if (!c->upgraded && c->type != CardType::STATUS && c->type != CardType::CURSE) {
                engine.actionManager.addAction(std::make_unique<UpgradeCardAction>(c));
            }
        }
    }
};

std::shared_ptr<AbstractPotion> makePotion_BLESSING_OF_THE_FORGE() {
    return std::make_shared<BlessingOfTheForge>();
}
