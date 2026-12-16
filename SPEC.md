# Order book: specification

The program reads commands from standard input, one per line, until end of input. It writes
events to standard output. Tests compare that output byte for byte with an expected file, so
the output format below is exact: single spaces, no trailing spaces, every line ends with `\n`.
Standard error is ignored, so print debugging there if you like.

The program's internal design is up to you. The tests only see standard input and output.

## Stages

| Stage | Adds                                                       | Status    |
|-------|------------------------------------------------------------|-----------|
| 1     | Limit orders, cancels, price-time matching, `PRINT`        | **now**   |
| 2     | Market orders, order modification                          | later     |
| 3     | Performance: large inputs under a time limit               | later     |
| 4     | Concurrency: several books served by several threads       | later     |

Each later stage adds to this file. Earlier behaviour never changes.

## Stage 1

### Values

- `id`: an integer in `[0, 2^63 - 1]`. It names one order.
- `price`: an integer number of ticks. It is valid only in `[1, 10^9]`.
- `qty`: an integer number of units. It is valid only in `[1, 10^9]`.
- An invalid price or quantity is still a well-formed integer in the signed 64-bit range, so
  it may be `0` or negative. It is rejected (see below), never a crash.

Input lines are well formed: the right number of tokens, separated by single spaces, with the
side spelled exactly `BUY` or `SELL`. Blank lines may appear and are ignored.

### Live orders

An order is *live* while it rests in the book with a remaining quantity above zero. It stops
being live when it is completely filled or cancelled. Only live orders count when a duplicate
id is checked, so an id can be reused once its order is no longer live.

### Commands

#### `ADD <id> <BUY|SELL> <price> <qty>`

Submits a limit order. The checks below run in this order, and the first that fails rejects
the order with no other effect:

1. `id` already belongs to a live order: `REJECT ADD <id> DUPLICATE_ID`
2. `price` is out of range: `REJECT ADD <id> INVALID_PRICE`
3. `qty` is out of range: `REJECT ADD <id> INVALID_QTY`

A valid order is then matched against the opposite side of the book:

- A buy order crosses any sell order with a price **at or below** the buy price.
  A sell order crosses any buy order with a price **at or above** the sell price.
- While the incoming order has quantity left and the best opposite order crosses, they trade.
  The best opposite order is the one with the best price (lowest ask for a buy, highest bid
  for a sell). Among orders at the same price, the one that became live first goes first.
- Each trade is for the smaller of the two remaining quantities, at the **resting** order's
  price. It prints one line:

  `TRADE <incoming_id> <resting_id> <price> <qty>`

- A resting order that reaches zero quantity leaves the book.
- If the incoming order still has quantity left once nothing crosses, it rests in the book
  with that quantity, behind every order already at its price.

An accepted order prints nothing except its trades.

#### `CANCEL <id>`

- If `id` is live, it is removed from the book: `CANCELLED <id> <remaining_qty>`
- Otherwise: `REJECT CANCEL <id> UNKNOWN_ID`

Cancelling an order does not change the queue position of any other order.

#### `PRINT`

Prints the book aggregated by price level, asks first, then bids:

```
BOOK
ASK <price> <total_qty> <order_count>
...
---
BID <price> <total_qty> <order_count>
...
END
```

Both sides are listed from the **highest** price to the lowest, so the best ask sits just above
`---` and the best bid just below it. `total_qty` is the sum of the remaining quantities of the
live orders at that price, and `order_count` is how many there are. A side with no orders
prints no lines; an empty book prints `BOOK`, `---`, `END`.

### Example

Input:

```
ADD 1 SELL 101 5
ADD 2 SELL 100 5
ADD 3 BUY 101 8
CANCEL 2
PRINT
```

Output:

```
TRADE 3 2 100 5
TRADE 3 1 101 3
REJECT CANCEL 2 UNKNOWN_ID
BOOK
ASK 101 2 1
---
END
```

## Tests

- `tests/visible/`: tests you can read. Each `<name>.in` has an expected `<name>.out`.
- Hidden tests live outside this repo. A failure shows only the test's name and the kind of
  failure (wrong output, crash, timeout), never the diff. Come to me when one fails.
  They check this spec more thoroughly than the visible tests do: edge cases, extreme values
  inside the stated ranges, and longer sequences of commands.

### Commands

```
make             # release build: build/release/order_book
make debug       # AddressSanitizer + UndefinedBehaviorSanitizer build: build/debug/order_book
make test        # visible tests against the debug build
make hidden      # hidden tests against the debug build
make test BUILD=release
make clean
```

Tests run against the sanitizer build by default: a memory error or undefined behaviour fails
the test even when the output happens to be right.
