#include "processing/order_book.h"

#include <gtest/gtest.h>

namespace mdp {
namespace test {

class OrderBookTest : public ::testing::Test {
protected:
  OrderBook book;
};

TEST_F(OrderBookTest, AddBidOrder) {
  book.add_order(1, 10000, 100, 'B');

  auto best_bid = book.get_best_bid();
  ASSERT_TRUE(best_bid.has_value());
  EXPECT_EQ(*best_bid, 10000);
}

TEST_F(OrderBookTest, AddAskOrder) {
  book.add_order(1, 10000, 100, 'S');

  auto best_ask = book.get_best_ask();
  ASSERT_TRUE(best_ask.has_value());
  EXPECT_EQ(*best_ask, 10000);
}

TEST_F(OrderBookTest, BestBidIsHighestPrice) {
  book.add_order(1, 10000, 100, 'B');
  book.add_order(2, 10200, 100, 'B');
  book.add_order(3, 9800, 100, 'B');

  auto best_bid = book.get_best_bid();
  ASSERT_TRUE(best_bid.has_value());
  EXPECT_EQ(*best_bid, 10200);
}

TEST_F(OrderBookTest, BestAskIsLowestPrice) {
  book.add_order(1, 10500, 50, 'S');
  book.add_order(2, 10300, 50, 'S');
  book.add_order(3, 10700, 50, 'S');

  auto best_ask = book.get_best_ask();
  ASSERT_TRUE(best_ask.has_value());
  EXPECT_EQ(*best_ask, 10300); // 最低價
}
TEST_F(OrderBookTest, DeleteOrder) {
  book.add_order(1, 10000, 100, 'B');
  book.delete_order(1);

  auto best_bid = book.get_best_bid();
  EXPECT_FALSE(best_bid.has_value());
}
TEST_F(OrderBookTest, ModifyOrder) {
  book.add_order(1, 10000, 100, 'B');
  book.modify_order(1, 200);

  auto levels = book.get_bid_levels(1);
  ASSERT_EQ(levels.size(), 1);
  EXPECT_EQ(levels[0].quantity, 200);
}
TEST_F(OrderBookTest, MultipleOrdersSamePrice) {
  book.add_order(1, 10000, 100, 'B');
  book.add_order(2, 10000, 150, 'B');

  auto levels = book.get_bid_levels(1);
  ASSERT_EQ(levels.size(), 1);
  EXPECT_EQ(levels[0].quantity, 250); // 100 + 150
  EXPECT_EQ(levels[0].order_count, 2);
}
TEST_F(OrderBookTest, GetBidLevels) {
  book.add_order(1, 10000, 100, 'B');
  book.add_order(2, 10100, 100, 'B');
  book.add_order(3, 10200, 100, 'B');

  auto levels = book.get_bid_levels(2);
  ASSERT_EQ(levels.size(), 2);
  EXPECT_EQ(levels[0].price, 10200); // 最高價在前
  EXPECT_EQ(levels[1].price, 10100);
}
TEST_F(OrderBookTest, EmptyBook) {
  EXPECT_FALSE(book.get_best_bid().has_value());
  EXPECT_FALSE(book.get_best_ask().has_value());
}

} // namespace test
} // namespace mdp
