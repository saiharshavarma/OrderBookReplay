#include "book.hpp"
#include "data_formats.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// Note: This no longer needs from_chars, as argument parsing is simplified.

void print_usage() {
    std::cout << "Usage: genfeed --out=PATH [--count=N] [--seed=U64]\n";
}

int main(int argc, char* argv[]) {
    std::string out_path;
    size_t count = 1000000;
    uint64_t seed = 42;

    // Simplified argument parsing for the new binary format generator
    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);
        if (arg.rfind("--out=", 0) == 0) {
            out_path = arg.substr(6);
        } else if (arg.rfind("--count=", 0) == 0) {
            count = std::stoul(arg.substr(8));
        } else if (arg.rfind("--seed=", 0) == 0) {
            seed = std::stoull(arg.substr(7));
        }
    }

    if (out_path.empty()) {
        print_usage();
        return 1;
    }

    std::ofstream out_file(out_path, std::ios::binary);
    if (!out_file) {
        std::cerr << "Error opening output file: " << out_path << '\n';
        return 1;
    }

    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<> op_dist(0.0, 1.0);
    std::uniform_int_distribution<book::Qty> qty_dist(1, 100);
    std::uniform_int_distribution<book::Price> px_dist(9900, 10100);
    std::uniform_int_distribution<int64_t> ts_delta_dist(1000, 10000);

    book::OrderId next_order_id = 1;
    std::vector<book::OrderId> live_orders;
    live_orders.reserve(count);
    
    for (size_t i = 0; i < count; ++i) {
        auto ts_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();

        // Decide whether to add or cancel.
        // Don't cancel if there are no live orders.
        if (!live_orders.empty() && op_dist(rng) > 0.6) {
            // Cancel an existing order
            std::uniform_int_distribution<size_t> order_index_dist(0, live_orders.size() - 1);
            size_t index_to_cancel = order_index_dist(rng);
            book::OrderId order_id_to_cancel = live_orders[index_to_cancel];

            FullCancelOrderMessage msg {
                .header = { .timestamp_ns = static_cast<uint64_t>(ts_ns), .type = data::MessageType::CancelOrder },
                .payload = { .order_id = order_id_to_cancel }
            };
            out_file.write(reinterpret_cast<const char*>(&msg), sizeof(msg));

            // Remove the canceled order from our live list
            std::swap(live_orders[index_to_cancel], live_orders.back());
            live_orders.pop_back();

        } else {
            // Add a new order
            FullAddOrderMessage msg {
                .header = { .timestamp_ns = static_cast<uint64_t>(ts_ns), .type = data::MessageType::AddOrder },
                .payload = {
                    .side = (op_dist(rng) < 0.5) ? book::Side::Bid : book::Side::Ask,
                    .price = px_dist(rng),
                    .qty = qty_dist(rng)
                }
            };
            out_file.write(reinterpret_cast<const char*>(&msg), sizeof(msg));
            live_orders.push_back(next_order_id++);
        }
    }

    return 0;
}
