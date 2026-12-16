// Entry point: reads commands from stdin and writes events to stdout, as SPEC.md describes.
// Keep parsing and printing here; matching belongs in the order book.

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#include "order_book.hpp"

namespace {

// The spec's name for each rejection.
std::string_view to_string(RejectReason reason) {
    switch (reason) {
        case RejectReason::DUPLICATE_ID:  return "DUPLICATE_ID";
        case RejectReason::INVALID_PRICE: return "INVALID_PRICE";
        case RejectReason::INVALID_QTY:   return "INVALID_QTY";
    }
    std::unreachable();
}

std::string_view to_string(CancelError error) {
    switch (error) {
        case CancelError::UNKNOWN_ID: return "UNKNOWN_ID";
    }
    std::unreachable();
}

// Reads the rest of `ADD <id> <BUY|SELL> <price> <qty>` and applies it.
void handle_add(OrderBook& book) {
    OrderId id = 0;
    std::string side;
    // Signed and 64-bit, so that invalid values reach the book unchanged.
    std::int64_t price = 0;
    std::int64_t qty = 0;
    std::cin >> id >> side >> price >> qty;

    const auto result = book.add_order(id, price, qty, side == "BUY" ? Side::BID : Side::ASK);
    if (!result) {
        std::cout << "REJECT ADD " << id << ' ' << to_string(result.error()) << '\n';
        return;
    }
    for (const Trade& trade : *result) {
        std::cout << "TRADE " << trade.incoming_id << ' ' << trade.resting_id << ' '
                  << trade.price << ' ' << trade.qty << '\n';
    }
}

// Reads the rest of `CANCEL <id>` and applies it.
void handle_cancel(OrderBook& book) {
    OrderId id = 0;
    std::cin >> id;

    const auto result = book.cancel_order(id);
    if (!result) {
        std::cout << "REJECT CANCEL " << id << ' ' << to_string(result.error()) << '\n';
        return;
    }
    std::cout << "CANCELLED " << id << ' ' << *result << '\n';
}

}  // namespace

int main() {
    OrderBook book;

    // >> skips all whitespace, so blank lines need no special handling.
    std::string command;
    while (std::cin >> command) {
        if (command == "ADD") {
            handle_add(book);
        } else if (command == "CANCEL") {
            handle_cancel(book);
        } else if (command == "PRINT") {
            book.PRINT();
        }
    }
    return 0;
}
