#pragma once

#include <memory>
#include "src/relic/AbstractRelic.h"

std::shared_ptr<AbstractRelic> createRelic(RelicId id);
