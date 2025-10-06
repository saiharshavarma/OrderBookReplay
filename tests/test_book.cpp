#include "book.hpp"
#include <gtest/gtest.h>

TEST(BookTest, AddAndCancel) {
    book::Book b;
    auto [trades1, id1] = b.add(book::Side::Bid, 100, 10);
    auto [trades2, id2] = b.add(book::Side::Bid, 101, 5);

    ASSERT_TRUE(id1.has_value());
    ASSERT_TRUE(id2.has_value());
    EXPECT_TRUE(trades1.empty());
    EXPECT_TRUE(trades2.empty());

    ASSERT_TRUE(b.best_bid().has_value());
    EXPECT_EQ(b.best_bid()->px, 101);
    EXPECT_EQ(b.best_bid()->qty, 5);

    b.cancel(id2.value());
    ASSERT_TRUE(b.best_bid().has_value());
    EXPECT_EQ(b.best_bid()->px, 100);
    EXPECT_EQ(b.best_bid()->qty, 10);
}

TEST(BookTest, SimpleMatch) {
    book::Book b;
    auto [trades1, resting_id] = b.add(book::Side::Ask, 100, 10);
    
    auto [trades2, aggressing_id] = b.add(book::Side::Bid, 100, 5);
    
    ASSERT_TRUE(resting_id.has_value());
    EXPECT_FALSE(aggressing_id.has_value()); // Should be fully filled

    ASSERT_EQ(trades2.size(), 1);
    EXPECT_EQ(trades2[0].px, 100);
    EXPECT_EQ(trades2[0].qty, 5);
    EXPECT_EQ(trades2[0].resting_order_id, resting_id.value());

    ASSERT_TRUE(b.best_ask().has_value());
    EXPECT_EQ(b.best_ask()->qty, 5);
    EXPECT_FALSE(b.best_bid().has_value());
}

TEST(BookTest, FillRestingOrder) {
    book::Book b;
    auto [_, resting_id] = b.add(book::Side::Ask, 100, 3);
    auto [trades, __] = b.add(book::Side::Bid, 100, 10);

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].qty, 3);
    EXPECT_EQ(trades[0].resting_order_id, resting_id.value());

    EXPECT_FALSE(b.best_ask().has_value());
    ASSERT_TRUE(b.best_bid().has_value());
    EXPECT_EQ(b.best_bid()->qty, 7);
}

TEST(BookTest, MatchMultipleOrders) {
    book::Book b;
    auto [_, id1] = b.add(book::Side::Ask, 100, 3);
    auto [__, id2] = b.add(book::Side::Ask, 100, 4);
    auto [trades, ___] = b.add(book::Side::Bid, 100, 10);

    ASSERT_EQ(trades.size(), 2);
    EXPECT_EQ(trades[0].qty, 3);
    EXPECT_EQ(trades[0].resting_order_id, id1.value());
    EXPECT_EQ(trades[1].qty, 4);
    EXPECT_EQ(trades[1].resting_order_id, id2.value());

    EXPECT_FALSE(b.best_ask().has_value());
    ASSERT_TRUE(b.best_bid().has_value());
    EXPECT_EQ(b.best_bid()->qty, 3); // Remaining qty
}

TEST(BookTest, MatchAcrossLevels) {
    book::Book b;
    auto [_, id1] = b.add(book::Side::Ask, 100, 5);
    auto [__, id2] = b.add(book::Side::Ask, 101, 5);
    auto [trades, ___] = b.add(book::Side::Bid, 101, 8);

    ASSERT_EQ(trades.size(), 2);
    EXPECT_EQ(trades[0].px, 100);
    EXPECT_EQ(trades[0].qty, 5);
    EXPECT_EQ(trades[0].resting_order_id, id1.value());
    
    EXPECT_EQ(trades[1].px, 101);
    EXPECT_EQ(trades[1].qty, 3);
    EXPECT_EQ(trades[1].resting_order_id, id2.value());

    ASSERT_TRUE(b.best_ask().has_value());
    EXPECT_EQ(b.best_ask()->px, 101);
    EXPECT_EQ(b.best_ask()->qty, 2);
    EXPECT_FALSE(b.best_bid().has_value());
}
