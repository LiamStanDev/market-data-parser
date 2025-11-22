#pragma once

#include "common/types.h"

#include <optional>

namespace mdp {

class MessageParser {
public:
  std::optional<OrderMessage> parse(const char *data, size_t lenght);
};

} // namespace mdp
