#include "processing/metric_calculator.h"

#include <optional>

namespace mdp {

double MetricCalculator::calculate_vwap(uint32_t symbol_id) const {
  auto it = vwap_data_.find(symbol_id);
  if (it == vwap_data_.end() || it->second.second == 0) {
    return 0.0;
  }

  const auto &[total_value, total_volume] = it->second;
  return total_value / static_cast<double>(total_volume);
}

std::optional<uint32_t>
MetricCalculator::calculate_spread(const OrderBook &book) const {
  auto best_bid = book.get_best_bid();
  auto best_ask = book.get_best_ask();

  if (!best_bid.has_value() || !best_ask.has_value()) {
    return std::nullopt;
  }

  if (*best_ask <= *best_bid) {
    return std::nullopt; // 無效的市場狀態（crossed market）
  }

  return *best_ask - *best_bid;
}

void MetricCalculator::on_trade(uint32_t symbol_id, uint32_t price,
                                uint32_t quantity) {
  auto &[total_value, total_volume] = vwap_data_[symbol_id];

  total_value += static_cast<double>(price) * quantity;
  total_volume += quantity;
}

} // namespace mdp
