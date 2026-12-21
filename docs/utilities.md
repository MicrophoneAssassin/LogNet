# Camp utilities

Part of the [roadmap](../PLAN.md). Four small programs that aren't games. This is a design, and nothing is built or scheduled yet.

| | Program | Effort | Needs from the server |
|---|---|:-:|---|
| ☐ | Campfire deck | 1 | Nothing |
| ☐ | Sun and moon | 2 | The campsite's place, saved for everyone |
| ☐ | Star guide | 4 | The same place |
| ☐ | Knot trainer | 4 | Nothing |

Effort uses the 1-5 scale in [games.md](games.md). Build them in this order: the deck is quick, and the star guide reuses the sun and moon maths. The knot trainer stands alone and can go anywhere.

They run on the phone, so they add almost no work for the board. They go in a Start menu folder, using the same folder support that [Bobtown](bobtown.md) needs. `Utilities` is the working name, since Bobtown has a Camp of its own.

## Campfire deck

Tap for the next card. One person reads it aloud, so each phone has its own deck and nothing is shared.

- Decks: story starters, would you rather, trivia (tap to see the answer), and questions for each other.
- No repeats until a deck runs out. The phone remembers which cards it has shown.
- Cards live in one plain file that is easy to edit, like `web/ref.html`. Write our own; don't copy a published game's.

## Sun and moon

Sunrise, sunset, last light, moonrise, moonset and the moon's phase, with "2 h 10 min of light left" at the top. A date picker shows other days of the trip.

- **Place:** phones only share their location with secure pages, so someone types the latitude and longitude once, before the trip. It is saved on the board for everyone.
- **Time:** the date, time and time zone come from the phone.
- **Edge cases:** some days have no moonrise or no moonset, and far enough north the sun may not set. Say so instead of showing a wrong time.
- **Tests:** compare with published tables for a few places and dates. Within 2 minutes is good enough. Hills and trees make the real sunset earlier.

## Star guide

A drawing of tonight's sky: bright stars, constellation lines, the moon and the planets you can see without a telescope.

- **Finding your way:** phones only share the compass with secure pages, so the page can't follow where you point. Pick a direction to face instead. Finding north from the Big Dipper gets its own card, and the sunset's direction is a second check.
- **Time slider:** see what rises later tonight.
- **Tonight's list:** a few things worth looking for, and whether the moon will drown out the faint ones.
- **Tap a star or constellation** for its name and a line about it.
- **Night Mode:** offer it on opening, with a reminder to turn the brightness down.
- **Data:** a few hundred stars should be enough to draw the main constellations. Check the star catalog's license before including it.

## Knot trainer

One drawing per step, with Back and Next, so it can be followed with a rope in hand.

- Start with the four knots already in Ref: bowline, taut-line hitch, clove hitch and trucker's hitch. Ref then links here.
- Each knot says what it is for, when not to trust it, and how to untie it.
- Show the working end in a different color and mark it with a shape too, since Night Mode removes color differences.
- Large buttons, because hands are busy.
- The risk is the drawings: one rope passing over instead of under makes a different knot. Do the clove hitch first to prove the drawing style, and tie each knot from the finished steps before ticking it off.

## Still open

- [ ] Folder name: `Utilities`, or something better.
- [ ] More knots after the first four.
