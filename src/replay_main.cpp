#include "book.hpp"
#include "data_formats.hpp"
#include "spsc_queue.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>

void print_percentiles(std::vector<long long>& latencies) {
    if (latencies.empty()) {
        std::cout << "p50: N/A, p95: N/A, p99: N/A\n";
        return;
    }
    std::sort(latencies.begin(), latencies.end());

    auto percentile = [&](double p) {
        size_t index = static_cast<size_t>(std::floor(p * latencies.size()));
        return latencies[std::min(index, latencies.size() - 1)];
    };

    std::cout << "Latency Percentiles (ns):\n"
              << "  p50: " << percentile(0.50) << "\n"
              << "  p95: " << percentile(0.95) << "\n"
              << "  p99: " << percentile(0.99) << "\n";
}

void io_thread_func(SPSCQueue<QueueItem>& queue, const std::string& file_path, size_t limit, std::atomic<bool>& reader_done) {
    std::ifstream file(file_path, std::ios::binary);
    size_t count = 0;
    
    data::MessageHeader header;
    while ((limit == 0 || count < limit) && file.read(reinterpret_cast<char*>(&header), sizeof(header))) {
        QueueItem item;
        item.payload.add_order.header = header;

        if (header.type == data::MessageType::AddOrder) {
            file.read(reinterpret_cast<char*>(&item.payload.add_order.payload), sizeof(data::AddOrderMessage));
            item.is_add_order = true;
        } else {
            file.read(reinterpret_cast<char*>(&item.payload.cancel_order.payload), sizeof(data::CancelOrderMessage));
            item.is_add_order = false;
        }

        auto now = std::chrono::steady_clock::now();
        item.io_thread_send_time_ns = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count());
        
        while (!queue.push(item)) {
            // Spin wait
        }
        count++;
    }
    reader_done = true;
}

void print_usage() {
    std::cout << "Usage: replay --file=PATH [--limit=N] [--verify_end_state]\n";
}

int main(int argc, char* argv[]) {
    std::string file_path;
    size_t limit = 0;
    bool verify_end_state = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);
        if (arg.rfind("--file=", 0) == 0) {
            file_path = arg.substr(7);
        } else if (arg.rfind("--limit=", 0) == 0) {
            limit = std::stoul(arg.substr(8));
        } else if (arg == "--verify_end_state") {
            verify_end_state = true;
        }
    }

    if (file_path.empty()) {
        print_usage();
        return 1;
    }

    SPSCQueue<QueueItem> queue(1024 * 64);
    std::atomic<bool> reader_done = false;
    
    auto start_time = std::chrono::steady_clock::now();

    std::thread reader_thread(io_thread_func, std::ref(queue), file_path, limit, std::ref(reader_done));

    book::Book order_book;
    size_t update_count = 0;
    size_t trade_count = 0;
    std::vector<long long> e2e_latencies; // Event timestamp to processed
    std::vector<long long> queue_latencies; // IO thread send to worker receipt
    std::vector<long long> processing_latencies; // Worker receipt to processed

    while (!reader_done || queue.pop()) {
        auto item_opt = queue.pop();
        if (!item_opt) {
            continue;
        }
        
        auto receipt_time = std::chrono::steady_clock::now();
        
        auto& item = *item_opt;
        
        if (item.is_add_order) {
            const auto& p = item.payload.add_order.payload;
            auto [trades, _] = order_book.add(p.side, p.price, p.qty);
            trade_count += trades.size();
        } else {
            const auto& p = item.payload.cancel_order.payload;
            order_book.cancel(p.order_id);
        }
        
        auto processed_time = std::chrono::steady_clock::now();
        
        auto e2e_latency = static_cast<long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(processed_time.time_since_epoch()).count()) -
                           static_cast<long long>(item.payload.add_order.header.timestamp_ns);

        auto queue_latency = static_cast<long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(receipt_time.time_since_epoch()).count()) -
                             static_cast<long long>(item.io_thread_send_time_ns);

        auto processing_latency = std::chrono::duration_cast<std::chrono::nanoseconds>(processed_time - receipt_time).count();
        
        e2e_latencies.push_back(e2e_latency);
        queue_latencies.push_back(queue_latency);
        processing_latencies.push_back(processing_latency);

        update_count++;
    }

    reader_thread.join();
    
    auto end_time = std::chrono::steady_clock::now();
    auto duration_s = std::chrono::duration<double>(end_time - start_time).count();
    double throughput = (duration_s > 0) ? (update_count / duration_s) : 0.0;

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Applied " << update_count << " updates in " << duration_s << " seconds.\n";
    std::cout << "Throughput: " << throughput / 1e6 << " M updates/sec\n";
    std::cout << "Total trades: " << trade_count << "\n\n";

    std::cout << "--- End-to-End Latency ---\n";
    print_percentiles(e2e_latencies);
    std::cout << "--- Queueing Latency ---\n";
    print_percentiles(queue_latencies);
    std::cout << "--- Book Processing Latency ---\n";
    print_percentiles(processing_latencies);
    
    if (verify_end_state) {
        std::cout << "\nFinal book state:\n";
        std::cout << "  Levels: " << order_book.levels() << "\n";
        if (auto bb = order_book.best_bid()) {
            std::cout << "  Best Bid: " << bb->px << " @ " << bb->qty << "\n";
        } else {
            std::cout << "  Best Bid: <empty>\n";
        }
        if (auto ba = order_book.best_ask()) {
            std::cout << "  Best Ask: " << ba->px << " @ " << ba->qty << "\n";
        } else {
            std::cout << "  Best Ask: <empty>\n";
        }
    }

    return 0;
}
