#pragma once

#include "book.hpp"
#include <cstdint>

namespace data {

enum class MessageType : uint8_t {
    AddOrder,
    CancelOrder,
};

struct MessageHeader {
    uint64_t    timestamp_ns;
    MessageType type;
};

struct AddOrderMessage {
    book::Side  side;
    book::Price price;
    book::Qty   qty;
};

struct CancelOrderMessage {
    book::OrderId order_id;
};

} // namespace data

// Ensure structs are packed without padding for safe binary I/O.
#pragma pack(push, 1)
struct FullAddOrderMessage {
    data::MessageHeader    header;
    data::AddOrderMessage  payload;
};

struct FullCancelOrderMessage {
    data::MessageHeader     header;
    data::CancelOrderMessage payload;
};
#pragma pack(pop)

// This is the item that will be passed between the I/O and worker threads.
struct QueueItem {
    // A union to hold any possible message payload read from the file.
    union MessagePayload {
        FullAddOrderMessage    add_order;
        FullCancelOrderMessage cancel_order;
    };

    MessagePayload payload;
    uint64_t       io_thread_send_time_ns;
    bool           is_add_order; // To easily distinguish message type
};
