#include "order_book.hpp"
#include <stdexcept>
#include <algorithm>
#include <cassert>
#include <iostream>
#include <ranges>

// Methods for `Order` class

void Order::fill(Qty fill_qty) {
    assert (fill_qty <= qty_);
    qty_ -= fill_qty;
}

bool Order::is_filled() const {
    return qty_ == 0;
}

bool Order::can_trade(Price opposing_price) const {
    if (side_ == Side::ASK) {
        return opposing_price >= price_;
    }
    return opposing_price <= price_;
}

// Methods for the `OrderBook` class

AddOrderResponse OrderBook::add_order(OrderId order_id, std::int64_t price, std::int64_t qty, Side side){
    
    constexpr Price MAX_PRICE = 1'000'000'000;
    constexpr Qty MAX_QTY = 1'000'000'000;

    // Duplicate ID
    if (live_orders_.contains(order_id)) {
        return std::unexpected(RejectReason::DUPLICATE_ID);
    }

    // Invalid Price
    if (price < 1 || price > MAX_PRICE) {
        return std::unexpected(RejectReason::INVALID_PRICE);
    }

    // Invalid Quantity
    if (qty < 1 || qty > MAX_QTY) {
        return std::unexpected(RejectReason::INVALID_QTY);
    }

    // Backend logic that matches the order.
    return match_order(Order{order_id, static_cast<Price>(price), static_cast<Qty>(qty), side});
}


CancelOrderResponse OrderBook::cancel_order(OrderId id) {
    if (!live_orders_.contains(id)) {
        return std::unexpected(CancelError::UNKNOWN_ID);
    }

    // Pointer chasing to get the order from the map.
    auto map_it = live_orders_.find(id); // Fetches an iterator into the map
    OrderIterator order_it = map_it->second; // The value in the map, which is an iterator into the list
    Order& order = *order_it; // Dereference the pointer

    // Save the quantity for later.
    Qty remaining_qty = order.qty();

    // Cancels the order from the book.
    cancel_resting_order(order);

    return remaining_qty;
}

void OrderBook::PRINT() const{
    std::cout << "BOOK" << '\n';

    // Printing ASK levels in the reverse ordering (native is ascending).
    for (const auto& [price, level] : asks_ | std::views::reverse) {
        std::cout << "ASK" << ' ' << price << ' ' << level.total_qty << ' ' << level.order_count << '\n';  
    }

    std::cout << "---" << '\n';

    // Printing the bid levels in the native descending ordering.
    for (const auto& [price, level] : bids_) {
        std::cout << "BID" << ' ' << price << ' ' << level.total_qty << ' ' << level.order_count << '\n';  
    }

    std::cout << "END" << '\n';
}   


std::vector<Trade> OrderBook::match_order(Order&& order){
    std::vector<Trade> trade_ops;

    // Lambda function that checks if there are any orders in the opposing side.
    auto has_opposite = [&] {
        return order.side() == Side::BID ? has_asks() : has_bids();
    };

    // Lambda function that gets the next best order from the opposing side.
    auto get_best_order = [&]() -> Order& {
        return order.side() == Side::BID ? lowest_ask() : highest_bid();
    };

    while (!order.is_filled() && has_opposite()) {
        Order& resting_order = get_best_order();
        
        // If we can't trade with the best opposing order, we can't trade at all.
        if (!order.can_trade(resting_order.price())) {
            break;
        }

        // Execute and log the trade.
        Trade trade = execute_trade(order, resting_order);
        trade_ops.push_back(trade);
    }

    if (!order.is_filled()) { 
        add_resting_order(order);
    }

    return trade_ops;
}

Trade OrderBook::execute_trade(Order& incoming_order, Order& resting_order) {

    // The amount these two orders will trade together.
    Qty trade_qty = std::min(incoming_order.qty(), resting_order.qty());

    // Create the trade object to return.
    Trade trade{incoming_order.id(), resting_order.id(), resting_order.price(), trade_qty};

    // Fill the qty in resting_order, and handle bookkeeping.
    fill_resting_order(resting_order, trade_qty);

    // Fill the qty in incoming_order.
    incoming_order.fill(trade_qty);

    return trade;
}

void OrderBook::fill_resting_order(Order& order, Qty trade_qty) {

    // Fetch the PriceLevel struct
    PriceLevel& price_level = price_level_at(order);
    
    price_level.total_qty -= trade_qty;
    order.fill(trade_qty);

    // Clean up the resting order if filled.
    if (order.is_filled()) {
        cancel_resting_order(order);
    } 
}

void OrderBook::cancel_resting_order(Order& order) {
    
    // Save the temporary values for use after deletion
    Side side = order.side();
    Price price = order.price();
    OrderId id = order.id();

    // Fetch the PriceLevel struct
    PriceLevel& price_level = price_level_at(order);

    // Reduce the order_count by one.
    price_level.order_count -= 1;

    // If there's any left, remove qty from price_level.
    price_level.total_qty -= order.qty();

    // Remove the order from the LinkedList queue by its iterator.
    OrderIterator order_it = live_orders_[id];
    price_level.queue.erase(order_it);

    // Clear the price level from either bids_ or asks_
    if (price_level.order_count == 0) {
        if (side == Side::ASK) {
            asks_.erase(price);
        } else {
            bids_.erase(price);
        }
    }

    // Clear this order's ID from the set.
    live_orders_.erase(id);
}

void OrderBook::add_resting_order(const Order& order) {

    // Fetch the PriceLevel struct
    PriceLevel& price_level = price_level_at(order);

    // Update the price_level
    price_level.total_qty += order.qty();
    price_level.order_count += 1;
    price_level.queue.push_back(order);

    // Track this order in the LinkedList queue as a live order
    OrderIterator order_it = std::prev(price_level.queue.end());
    live_orders_.emplace(order.id(), order_it);
}

bool OrderBook::has_asks() const {
    return !asks_.empty();
}

bool OrderBook::has_bids() const {
    return !bids_.empty();
}

Order& OrderBook::lowest_ask() {
    assert(has_asks());
    auto iterator = asks_.begin();
    OrderQueue& queue =  iterator->second.queue;
    return queue.front();
}

Order& OrderBook::highest_bid() {
    assert(has_bids());
    auto iterator = bids_.begin();
    OrderQueue& queue =  iterator->second.queue;
    return queue.front();
}

PriceLevel& OrderBook::price_level_at(const Order& order) {
    if (order.side() == Side::ASK) {
        return asks_[order.price()];
    }
    return bids_[order.price()];
}