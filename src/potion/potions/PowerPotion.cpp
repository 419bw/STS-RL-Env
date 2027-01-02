#include "src/potion/AbstractPotion.h"
#include "src/generated/CharacterData.gen.h"
#include "src/potion/potions/DiscoveryHelper.h"

class PowerPotion final : public AbstractPotion {
public:
    PowerPotion() : AbstractPotion(PotionId::POWER_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        CardColor color = getCharacterDef(engine.runState->characterId).color;
        queueDiscoveryPotionSelection(engine, color, CardType::POWER);
    }
};

std::shared_ptr<AbstractPotion> makePotion_POWER_POTION() {
    return std::make_shared<PowerPotion>();
}
