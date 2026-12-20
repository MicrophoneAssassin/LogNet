# 45s rules

Part of the [roadmap](../PLAN.md).

House rules confirmed by Casey are marked **(confirmed)**. No authoritative source was found for this exact two-player version. Ranking, robbing and reneging were compared with pagat.com's closely related Twenty-Five.

**Deal:** 52 cards, 5 each (3 then 2). Turn up the next card; its suit is trump. First dealer is random, then the deal alternates. The non-dealer leads the first trick **(confirmed)**; after that, the trick winner leads.

**Ranking, high to low.** A♥ is always the third-highest trump.

| Suit | As trump | Not trump |
|---|---|---|
| ♠ ♣ | 5 J A♥ A K Q 2 3 4 6 7 8 9 10 | K Q J A 2 3 4 5 6 7 8 9 10 |
| ♦ | 5 J A♥ A♦ K Q 10 9 8 7 6 4 3 2 | K Q J 10 9 8 7 6 5 4 3 2 A♦ |
| ♥ | 5 J A♥ K Q 10 9 8 7 6 4 3 2 | K Q J 10 9 8 7 6 5 4 3 2 |

**Robbing:** before the first trick, whoever holds the ace of trumps may swap any other card for the turned-up card. This includes the dealer **(confirmed)**. If the turned-up card is itself the ace, the dealer may take it in exchange for any card. Robbing is optional. When hearts are trump, A♥ is the ace of trumps.

Both players tap "Ready" on every hand, and only an eligible player also sees Rob / Keep. That way the prompt never reveals who holds the ace. Robbing itself is done in the open: the other player sees that the turned-up card was taken, but not which card was given up.

**Playing to a trick**

- Non-trump led: follow suit or play a trump. If you can't follow suit, play anything.
- Trump led (A♥ always counts as a trump): play a trump if you have one, with one exception. A 5 of trumps, J of trumps or A♥ that outranks the **led** card may be held back.
- So if every trump you hold may be held back, any card is legal. Otherwise you must play a trump, and any trump will do.
- The highest trump wins, or the highest card of the led suit if no trump was played.

**Scoring:** 5 points per trick, plus 5 to the player who won the trick with the highest trump played that hand. If no trump was played there is no bonus, so a hand is worth 30 points, or 25 without one.

**Winning:** scores are checked only after the full hand **(confirmed)**. The higher score at 45 or more wins. If tied at 45 or more, play another hand **(confirmed)**, and repeat until the tie breaks.

**Required tests:** every ranking table; robbing by each player, with the ace turned up, and with hearts as trump; holding back against lower and higher led trumps; A♥ led when hearts aren't trump; hands with no trump; 15-15 splits and ties; no hidden card in any opponent or spectator view; save and restore at every step; thousands of random full matches without an illegal state.

**Interface:** large sharp-cornered cards in text/SVG, a clear trump banner, a `[TRUMP]` tag on trump cards including A♥, illegal cards greyed out, and a summary after each hand, which stays until the next dealer deals.
