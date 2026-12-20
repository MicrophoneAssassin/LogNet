# Auction 45s rules

Part of the [roadmap](../PLAN.md).

LogNet plays Auction 45s, not plain 45s with a turned-up trump. House rules confirmed by Casey are marked **(confirmed)**. No authoritative source was found for these exact rules. Ranking and reneging were compared with pagat.com's closely related Twenty-Five.

**Players:** 2 to 4 **(confirmed)**. Two or three play each for themselves. Four play as two partnerships, sitting across: seats 1 and 3 against 2 and 4. Bots can fill any seat.

**Deal:** 52 cards, 5 each (3 then 2, starting on the dealer's left), then 3 face down as the kitty **(confirmed)**. The first dealer sits on the right of the player chosen to start, and the deal passes to the left.

**Bidding (confirmed):** starting on the dealer's left, each player bids once: 15, 20, 25 or 30, or passes. Each bid must be higher than the last; the dealer can't hold at the same amount. If everyone passes, the cards are thrown in and the next player deals.

**Trump and the draw (confirmed):** the high bidder names trump and takes the kitty. Then, starting on the dealer's left with the bidder last, each player throws away any cards face down and is dealt as many from the stock. The bidder holds 8, so throws away at least 3, and everyone ends with 5. How many each drew is public; which cards is not. There is no turned-up card and no robbing.

**Ranking, high to low.** A♥ is always the third-highest trump.

| Suit | As trump | Not trump |
|---|---|---|
| ♠ ♣ | 5 J A♥ A K Q 2 3 4 6 7 8 9 10 | K Q J A 2 3 4 5 6 7 8 9 10 |
| ♦ | 5 J A♥ A♦ K Q 10 9 8 7 6 4 3 2 | K Q J 10 9 8 7 6 5 4 3 2 A♦ |
| ♥ | 5 J A♥ K Q 10 9 8 7 6 4 3 2 | K Q J 10 9 8 7 6 5 4 3 2 |

**Playing to a trick**

- The player on the dealer's left leads the first trick; after that, the trick winner leads. Not yet confirmed: some tables have the bidder lead.
- Non-trump led: follow suit or play a trump. If you can't follow suit, play anything.
- Trump led (A♥ always counts as a trump): play a trump if you have one, with one exception. A 5 of trumps, J of trumps or A♥ that outranks the **led** card may be held back.
- So if every trump you hold may be held back, any card is legal. Otherwise you must play a trump, and any trump will do.
- The highest trump wins, or the highest card of the led suit if no trump was played.

**Scoring:** 5 points per trick, plus 5 to the side that won the trick with the highest trump played that hand. A hand is worth 30, or 25 with no trump played. If the bidder's side takes at least its bid, it scores everything it took; if not, it is set and loses the bid, and may go below zero. Everyone else scores what they took. There is no 30-for-60 bid.

**Winning (confirmed):** play to 120, with scores checked only after the full hand. If the bidder's side makes its bid and reaches 120, it wins, even if another side also passed 120 that hand. Otherwise the highest score at 120 or more wins; if that is tied, play another hand.

**Required tests:** every ranking table; outbidding, and everyone passing; the kitty, the draw order, and the bidder's at-least-3 discard; holding back against lower and higher led trumps; A♥ led when hearts aren't trump; hands with no trump; making and being set; partnerships; the bidder going out first, the highest at 120, and ties; no hidden card (other hands, kitty, stock, discards) in any view; save and restore at every step; random full matches for 2, 3 and 4 players without an illegal state.

**Interface:** large sharp-cornered cards in text/SVG, a banner with the high bid and then the trump, a `[TRUMP]` tag on trump cards including A♥, illegal cards greyed out, cards picked to throw away dimmed and crossed out, and a summary after each hand, which stays until the next dealer deals.
