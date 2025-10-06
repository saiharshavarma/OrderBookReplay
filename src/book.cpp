#include "book.hpp"

#include <numeric>

namespace book {

Book::Book() : next_order_id_(1) {}

std::pair<std::vector<Trade>, std::optional<OrderId>> Book::add(Side s, Price px, Qty q) {
    if (q <= 0) {
        return {{}, std::nullopt};
    }

    const OrderId order_id = next_order_id_++;
    std::vector<Trade> trades;
    Qty remaining_qty = q;
    std::optional<OrderId> resting_order_id = std::nullopt;

    if (s == Side::Bid) {
        while (remaining_qty > 0 && !asks_.empty() && px >= asks_.begin()->first) {
            auto& [ask_px, ask_level] = *asks_.begin();
            
            for (auto it = ask_level.begin(); it != ask_level.end() && remaining_qty > 0; ) {
                Order& resting_order = *it;
                const Qty trade_qty = std::min(remaining_qty, resting_order.qty);

                trades.push_back({order_id, resting_order.id, ask_px, trade_qty});
                
                remaining_qty -= trade_qty;
                resting_order.qty -= trade_qty;

                if (resting_order.qty == 0) {
                    orders_.erase(resting_order.id);
                    it = ask_level.erase(it);
                } else {
                    ++it;
                }
            }

            if (ask_level.empty()) {
                asks_.erase(asks_.begin());
            }
        }

        if (remaining_qty > 0) {
            auto& level = bids_[px];
            level.push_back({order_id, remaining_qty});
            orders_[order_id] = {s, px, std::prev(level.end())};
            resting_order_id = order_id;
        }
    } else { // Ask side
        while (remaining_qty > 0 && !bids_.empty() && px <= bids_.begin()->first) {
            auto& [bid_px, bid_level] = *bids_.begin();

            for (auto it = bid_level.begin(); it != bid_level.end() && remaining_qty > 0; ) {
                Order& resting_order = *it;
                const Qty trade_qty = std::min(remaining_qty, resting_order.qty);

                trades.push_back({order_id, resting_order.id, bid_px, trade_qty});

                remaining_qty -= trade_qty;
                resting_order.qty -= trade_qty;

                if (resting_order.qty == 0) {
                    orders_.erase(resting_order.id);
                    it = bid_level.erase(it);
                } else {
                    ++it;
                }
            }
            if (bid_level.empty()) {
                bids_.erase(bids_.begin());
            }
        }

        if (remaining_qty > 0) {
            auto& level = asks_[px];
            level.push_back({order_id, remaining_qty});
            orders_[order_id] = {s, px, std::prev(level.end())};
            resting_order_id = order_id;
        }
    }
    
    return {trades, resting_order_id};
}

Book::Book(const Book& other)
    : bids_(other.bids_),
      asks_(other.asks_),
      next_order_id_(other.next_order_id_) {
    
    // Rebuild the orders_ map with valid iterators
    for (auto& [price, level] : bids_) {
        for (auto it = level.begin(); it != level.end(); ++it) {
            orders_[it->id] = {Side::Bid, price, it};
        }
    }
    for (auto& [price, level] : asks_) {
        for (auto it = level.begin(); it != level.end(); ++it) {
            orders_[it->id] = {Side::Ask, price, it};
        }
    }
}

void Book::cancel(OrderId id) {
    auto it = orders_.find(id);
    if (it == orders_.end()) {
        return; // Order not found
    }

    const auto& info = it->second;
    if (info.side == Side::Bid) {
        auto& level = bids_.at(info.px);
        level.erase(info.location);
        if (level.empty()) {
            bids_.erase(info.px);
        }
    } else {
        auto& level = asks_.at(info.px);
        level.erase(info.location);
        if (level.empty()) {
            asks_.erase(info.px);
        }
    }

    orders_.erase(it);
}

std::optional<Level> Book::best_bid() const noexcept {
    if (bids_.empty()) {
        return std::nullopt;
    }
    const auto& [px, level] = *bids_.begin();
    const Qty total_qty = std::accumulate(level.begin(), level.end(), 0LL,
        [](Qty sum, const Order& o) { return sum + o.qty; });
    return Level{px, total_qty};
}

std::optional<Level> Book::best_ask() const noexcept {
    if (asks_.empty()) {
        return std::nullopt;
    }
    const auto& [px, level] = *asks_.begin();
    const Qty total_qty = std::accumulate(level.begin(), level.end(), 0LL,
        [](Qty sum, const Order& o) { return sum + o.qty; });
    return Level{px, total_qty};
}

size_t Book::levels() const noexcept {
    return bids_.size() + asks_.size();
}

} // namespace book
