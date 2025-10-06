#pragma once

#include "data_formats.hpp"
#include <istream>

namespace book {

// A union to hold any possible message payload
union MessagePayload {
    data::AddOrderMessage    add_order;
    data::CancelOrderMessage cancel_order;
};

// Represents a single update read from the binary feed
struct BinaryUpdate {
    data::MessageHeader header;
    MessagePayload      payload;
};

inline bool read_binary_update(std::istream& in, BinaryUpdate& out) {
    in.read(reinterpret_cast<char*>(&out.header), sizeof(out.header));
    if (!in) {
        return false;
    }

    switch (out.header.type) {
        case data::MessageType::AddOrder:
            in.read(reinterpret_cast<char*>(&out.payload.add_order), sizeof(out.payload.add_order));
            break;
        case data::MessageType::CancelOrder:
            in.read(reinterpret_cast<char*>(&out.payload.cancel_order), sizeof(out.payload.cancel_order));
            break;
        default:
            // Unknown message type, stream is likely corrupted
            return false;
    }

    return !!in;
}

} // namespace book
