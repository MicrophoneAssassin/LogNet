// Reeling in a fish: hold to pull, let go when it runs. Only the numbers; the
// page draws them. The phone runs this itself, so Wi-Fi delay doesn't matter.
//
//   line     how far out the fish is: 0 is landed, 1 is gone
//   strain   on the line: 1 is about to snap, 0 is slack
//   running  the fish is pulling away

const STEP = 1 / 60;
const SNAP_AFTER = 0.35; // seconds in the red
const SLACK = 0.1;
const SLACK_AFTER = 2.2;

export class Reel {
  line = 0.7;
  strain = 0.3;
  running = false;
  ended = null; // "landed", "snapped", "slack" or "far"
  #red = 0;
  #slack = 0;
  #turn;
  #left = 0;
  #held = false;

  // `pull` is 5 to 95, from the server. `easy` is this phone's own setting.
  constructor(pull, easy = false, random = Math.random) {
    this.power = pull / 100;
    this.easy = easy;
    this.random = random;
    this.#turn = 1.2;
  }

  get red() {
    return this.strain >= 1;
  }

  advance(seconds, holding) {
    this.#left += Math.min(seconds, 0.25); // a phone that stalled gets no leap
    while (this.#left >= STEP && !this.ended) {
      this.#left -= STEP;
      this.#step(holding);
    }
  }

  #step(holding) {
    const { power, running, easy } = this;
    this.#turn -= STEP;
    if (this.#turn <= 0) {
      this.running = !running;
      this.#turn = this.running ? 0.6 + power * 0.7 + this.random() * 0.5 : 2.3 - power * 0.7 + this.random() * 1.1;
    }
    // Each new tug jerks the line, so tapping away without looking doesn't pay.
    if (holding && !this.#held) this.strain += running ? 0.25 : 0.14;
    this.#held = holding;
    let target, rate, move;
    if (holding) {
      target = running ? 1.2 + power * 0.35 : 0.5 + power * 0.2;
      if (easy) target *= running ? 0.8 : 0.9;
      rate = 1.1 + power * 0.55;
      move = running ? -0.02 : power * 0.02 - 0.125;
    } else {
      target = running ? 0.35 + power * 0.25 : 0;
      rate = 2.4;
      move = running ? 0.03 + power * 0.045 : 0.03;
      if (easy) move *= 0.6;
    }
    this.strain += (target - this.strain) * rate * STEP;
    this.line += move * STEP;
    this.#red = this.strain >= 1 ? this.#red + STEP : 0;
    this.#slack = this.strain < SLACK ? this.#slack + STEP : 0;
    if (this.line <= 0) this.ended = "landed";
    else if (this.line >= 1) this.ended = "far";
    else if (this.#red > SNAP_AFTER) this.ended = "snapped";
    else if (this.#slack > SLACK_AFTER) this.ended = "slack";
  }
}
