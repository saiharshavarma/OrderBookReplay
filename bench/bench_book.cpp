#include "book.hpp"
#include <benchmark/benchmark.h>
#include <random>
#include <vector>

// Helper to create a book and return a list of live order IDs
std::pair<book::Book, std::vector<book::OrderId>> create_book_with_ids(size_t size) {
    book::Book b;
    std::vector<book::OrderId> ids;
    ids.reserve(size * 2);
    std::mt19937_64 rng(42);
    auto s_size = static_cast<book::Price>(size);
    std::uniform_int_distribution<book::Price> price_dist(100000 - s_size, 100000 + s_size);
    std::uniform_int_distribution<book::Qty> qty_dist(1, 100);

    for (size_t i = 0; i < size; ++i) {
        if (auto [trades, id] = b.add(book::Side::Bid, price_dist(rng), qty_dist(rng)); id) {
            ids.push_back(id.value());
        }
        if (auto [trades, id] = b.add(book::Side::Ask, price_dist(rng), qty_dist(rng)); id) {
            ids.push_back(id.value());
        }
    }
    return {std::move(b), std::move(ids)};
}

static void BM_BookAdd(benchmark::State& state) {
    const auto book_size = static_cast<size_t>(state.range(0));
    auto [b_template, _] = create_book_with_ids(book_size);
    
    std::mt19937_64 rng(123);
    auto s_book_size = static_cast<book::Price>(book_size);
    std::uniform_int_distribution<book::Price> price_dist(100000 - s_book_size, 100000 + s_book_size);
    std::uniform_int_distribution<book::Qty> qty_dist(1, 100);
    
    for (auto _ : state) {
        state.PauseTiming();
        book::Book b = b_template;
        state.ResumeTiming();
        
        benchmark::DoNotOptimize(b.add(book::Side::Bid, price_dist(rng), qty_dist(rng)));
    }
}
BENCHMARK(BM_BookAdd)->RangeMultiplier(10)->Range(100, 100000);

static void BM_BookCancel(benchmark::State& state) {
    const auto book_size = static_cast<size_t>(state.range(0));
    auto [b_template, ids] = create_book_with_ids(book_size);

    std::mt19937_64 rng(123);
    std::uniform_int_distribution<size_t> idx_dist(0, ids.size() - 1);

    for (auto _ : state) {
        state.PauseTiming();
        book::Book b = b_template;
        book::OrderId id_to_cancel = ids[idx_dist(rng)];
        state.ResumeTiming();
        
        b.cancel(id_to_cancel);
    }
}
BENCHMARK(BM_BookCancel)->RangeMultiplier(10)->Range(100, 100000);

static void BM_BookMatch(benchmark::State& state) {
    const auto book_size = static_cast<size_t>(state.range(0));
    auto [b_template, _] = create_book_with_ids(book_size);
    
    for (auto _ : state) {
        state.PauseTiming();
        book::Book b = b_template;
        book::Price matching_price = b.best_ask()->px;
        state.ResumeTiming();
        
        benchmark::DoNotOptimize(b.add(book::Side::Bid, matching_price, 1));
    }
}
BENCHMARK(BM_BookMatch)->RangeMultiplier(10)->Range(100, 100000);

BENCHMARK_MAIN();
