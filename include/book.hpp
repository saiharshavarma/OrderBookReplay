#pragma once

#include <cstdint>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace book {

using Price   = int64_t;
using Qty     = int64_t;
using OrderId = uint64_t;

enum class Side { Bid, Ask };

struct Level {
    Price px;
    Qty qty;
};

struct Order {
    OrderId id;
    Qty     qty;
};

struct Trade {
    OrderId aggressing_order_id;
    OrderId resting_order_id;
    Price   px;
    Qty     qty;
};

// A price level is a queue of orders at the same price.
using PriceLevel = std::list<Order>;

class Book {
public:
    Book(); // Constructor to initialize order ID generator
    Book(const Book& other); // Copy constructor

    std::pair<std::vector<Trade>, std::optional<OrderId>> add(Side s, Price px, Qty q);
    void cancel(OrderId id);

    std::optional<Level> best_bid() const noexcept;
    std::optional<Level> best_ask() const noexcept;

    size_t levels() const noexcept;

private:
    using BidBook = std::map<Price, PriceLevel, std::greater<Price>>;
    using AskBook = std::map<Price, PriceLevel, std::less<Price>>;

    BidBook bids_;
    AskBook asks_;

    // For O(1) cancel lookup
    struct OrderInfo {
        Side    side;
        Price   px;
        PriceLevel::iterator location;
    };
    std::unordered_map<OrderId, OrderInfo> orders_;

    OrderId next_order_id_;
};

} // namespace book
