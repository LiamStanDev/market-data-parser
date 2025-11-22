#pragma once

#include "processing/order_book.h"

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <utility>
namespace mdp {

class MetricCalculator {
public:
  double calculate_vwap(uint32_t symbol_id) const;
  std::optional<uint32_t> calculate_spread(const OrderBook &book) const;
  void on_trade(uint32_t symbol_id, uint32_t price, uint32_t quantity);

private:
  // Symbol -> (累積價值, 累積數量)
  std::unordered_map<uint32_t, std::pair<double, uint64_t>> vwap_data_;
};

} // namespace mdp
