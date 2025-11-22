#include "parser/message_parser.h"

#include "common/types.h"
#include <cstring>
#include <optional>

namespace mdp {

std::optional<OrderMessage> MessageParser::parse(const char *data,
                                                 size_t length) {
  if (length < sizeof(OrderMessage)) {
    return std::nullopt;
  }

  OrderMessage msg;
  std::memcpy(&msg, data, sizeof(OrderMessage));
  return msg;
}

} // namespace mdp
