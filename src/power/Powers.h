#pragma once

#include <memory>
#include "src/power/AbstractPower.h"

std::shared_ptr<AbstractPower> createPower(PowerId id, int amount);
