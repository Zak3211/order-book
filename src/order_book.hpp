#pragma once

#include <cstdint>
#include <list>
#include <map>
#include <vector>
#include <functional>
#include <expected>
#include <unordered_map>

// The limit order book: resting orders, matching and cancels.
// Its types, containers and the way it reports trades back to main are yours to design.

// Order class Type aliases
using OrderId = std::uint64_t;
using Price = std::uint32_t;
using Qty = std::uint32_t;

// Represents whether an Order is a Bid or an Ask
enum class Side { BID, ASK };

// Order object representing both Buy and Sell orders
class Order {
public: 
    Order(OrderId id, Price price, Qty qty, Side side) : id_(id), price_(price), qty_(qty), side_(side) {}

    // Fills `fill_qty` amount of the current order
    void fill(Qty fill_qty);
    
    // Returns True if the Order has no Qty left to fill.
    bool is_filled() const;
    
    // Returns True if the Order is willing to trade at the opposing price.
    bool can_trade(Price opposing_price) const;

    // Getter methods
    OrderId id() const { return id_; }
    Price price() const { return price_; }
    Qty qty() const { return qty_; }
    Side side() const {return side_;}


private:
    OrderId id_;
    Price price_;
    Qty qty_;
    Side side_;
};


// Order book type aliases
using OrderQueue = std::list<Order>;
using OrderIterator = OrderQueue::iterator;

// Struct representing a trade operation
struct Trade {
    OrderId incoming_id;
    OrderId resting_id;
    Price price;
    Qty qty;
};

// Struct storing all required information for a given price level
struct PriceLevel {
    OrderQueue queue;
    uint64_t total_qty = 0;
    uint32_t order_count = 0;
};

// Asks and Bids types for autosorting by PriceLevel
using Asks = std::map<Price, PriceLevel>; // The best ask is the lowest sell price
using Bids = std::map<Price, PriceLevel, std::greater<Price>>; // The best bid is the highest buy price

// Response type to the operation `ADD`
enum class RejectReason { DUPLICATE_ID, INVALID_PRICE, INVALID_QTY };
using AddOrderResponse = std::expected<std::vector<Trade>, RejectReason>;

// Response type to the operation `CANCEL`
enum class CancelError { UNKNOWN_ID};
using CancelOrderResponse = std::expected<Qty, CancelError>;

class OrderBook {
public:

    // Public API method to add an order to the book. Attempts to fill 
    // as much Qty of the given Order as possible, and rests the rest
    AddOrderResponse add_order(OrderId order_id, std::int64_t price, std::int64_t qty, Side side);

    // Public API method to cancel an order from the book. Returns CancelError if 
    // the ID is not found in the book.
    CancelOrderResponse cancel_order(OrderId order_id);

    // Public API method to print an overview of the book.
    void PRINT() const;

private:

    // Bids and Asks for the book
    Bids bids_;
    Asks asks_;

    // Stores the live IDs in the order book.
    std::unordered_map<OrderId, OrderIterator> live_orders_;

    // Private methods

    // Attempts to fill the order against the resting orders in the book.
    // Returns a vector of `Trade` of the executed trades.
    std::vector<Trade> match_order(Order&& order);

    // Executes a trade of incoming_order against the next valid
    // resting_order from the other side of the book.
    Trade execute_trade(Order& incoming_order, Order& resting_order);

    // Handles the bookkeeping of filling a some qty of a resting order.
    void fill_resting_order(Order& order, Qty trade_qty);

    // Handles the bookkeeping of removing a leading order from the book.
    void cancel_resting_order(Order& order);

    // Adds a resting order to the book.
    void add_resting_order(const Order& order);

    // Returns the oldest `Order` at the lowest `Price` level from `asks_`.
    Order& lowest_ask();

    // Returns the oldest `Order` at the highest `Price` level from `bids_`.
    Order& highest_bid();

    // Helper functions that check whether there are resting asks / bids.
    bool has_asks() const;
    bool has_bids() const;

    // Helper function to get the price_level struct for a given order.
    PriceLevel& price_level_at(const Order& order);

};
