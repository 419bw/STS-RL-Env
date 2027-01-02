#include "src/power/AbstractPower.h"
#include "src/card/AbstractCard.h"
#include "src/character/Character.h"
#include "src/core/Queries.h"

class CorruptionPower final : public AbstractPower {
public:
    explicit CorruptionPower(int amount) : AbstractPower(PowerId::CORRUPTION, amount) {}

    void onQuery(CardCostQuery& query) override {
        if (query.player == getOwner().get()
            && query.card->type == CardType::SKILL
            && query.card->cost != -1) {
            query.cost = 0;
        }
    }

    void onQuery(CardExhaustQuery& query) override {
        if (query.player == getOwner().get() && query.card->type == CardType::SKILL) {
            query.exhaust = true;
        }
    }
};

std::shared_ptr<AbstractPower> makePower_CORRUPTION(int amount) {
    return std::make_shared<CorruptionPower>(amount);
}
