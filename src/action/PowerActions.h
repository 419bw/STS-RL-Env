#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include <memory>

class ApplyPowerAction : public AbstractAction {
    std::shared_ptr<Character> source;
    std::shared_ptr<Character> target;
    std::shared_ptr<AbstractPower> power;
public:
    ApplyPowerAction(std::shared_ptr<Character> src,
                     std::shared_ptr<Character> tgt,
                     std::shared_ptr<AbstractPower> p);
    bool update(GameEngine& engine) override;
};

class ReducePowerAction : public AbstractAction {
    std::shared_ptr<Character> target;
    std::shared_ptr<AbstractPower> power;
    int reduceAmount;
public:
    ReducePowerAction(std::shared_ptr<Character> t, std::shared_ptr<AbstractPower> p, int a);
    bool update(GameEngine& engine) override;
};

class RemoveSpecificPowerAction : public AbstractAction {
    std::shared_ptr<Character> target;
    std::shared_ptr<AbstractPower> power;
public:
    RemoveSpecificPowerAction(std::shared_ptr<Character> t, std::shared_ptr<AbstractPower> p);
    bool update(GameEngine& engine) override;
};
