#include "processing/metric_calculator.h"
#include "processing/order_book.h"
#include <gtest/gtest.h>

namespace mdp {
namespace test {
TEST(MetricCalculatorTest, VWAPSingleTrade) {
  MetricCalculator calc;

  calc.on_trade(1, 10000, 100); // price=10000, qty=100

  double vwap = calc.calculate_vwap(1);
  EXPECT_DOUBLE_EQ(vwap, 10000.0);
}
TEST(MetricCalculatorTest, VWAPMultipleTrades) {
  MetricCalculator calc;

  // Trade 1: price=10000, qty=100 → value=1,000,000
  // Trade 2: price=10200, qty=200 → value=2,040,000
  // Total: value=3,040,000, volume=300
  // VWAP = 3,040,000 / 300 = 10133.33...

  calc.on_trade(1, 10000, 100);
  calc.on_trade(1, 10200, 200);

  double vwap = calc.calculate_vwap(1);
  EXPECT_NEAR(vwap, 10133.333, 0.01);
}
TEST(MetricCalculatorTest, VWAPNoTrades) {
  MetricCalculator calc;

  double vwap = calc.calculate_vwap(1);
  EXPECT_DOUBLE_EQ(vwap, 0.0);
}
TEST(MetricCalculatorTest, SpreadCalculation) {
  MetricCalculator calc;
  OrderBook book;

  book.add_order(1, 10000, 100, 'B'); // Best Bid = 10000
  book.add_order(2, 10500, 50, 'S');  // Best Ask = 10500

  auto spread = calc.calculate_spread(book);
  ASSERT_TRUE(spread.has_value());
  EXPECT_EQ(*spread, 500); // 10500 - 10000
}
TEST(MetricCalculatorTest, SpreadEmptyBook) {
  MetricCalculator calc;
  OrderBook book;

  auto spread = calc.calculate_spread(book);
  EXPECT_FALSE(spread.has_value());
}
TEST(MetricCalculatorTest, SpreadNoBids) {
  MetricCalculator calc;
  OrderBook book;

  book.add_order(1, 10500, 50, 'S'); // 只有 Ask

  auto spread = calc.calculate_spread(book);
  EXPECT_FALSE(spread.has_value());
}
TEST(MetricCalculatorTest, MultipleSymbols) {
  MetricCalculator calc;

  calc.on_trade(1, 10000, 100);
  calc.on_trade(2, 20000, 50);

  EXPECT_DOUBLE_EQ(calc.calculate_vwap(1), 10000.0);
  EXPECT_DOUBLE_EQ(calc.calculate_vwap(2), 20000.0);
}
} // namespace test
} // namespace mdp
