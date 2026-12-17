// Quantum walk, inspired by Robin Baumgarten's brilliant Quantum Jungle: https://www.wobblylabs.com/quantum-jungle
//
// The 19 rings are the vertices of a graph, and the 42 places where neighboring rings touch
// (`connections` in Map.h) are its edges. A quantum particle walks this graph: its state is one
// complex amplitude per ring, which evolves smoothly by Schrödinger's equation with the graph's
// adjacency matrix as the Hamiltonian (a continuous-time quantum walk). Nothing is measured while it
// walks, so the amplitudes spread from ring to ring and interfere.
//
// Like Quantum Jungle, it runs in three phases:
//   1. Select: the pads' rings pulse dimly in green, inviting a touch, and touched pads' rings light up
//      solid green; these are the particle's starting positions,
//      a superposition when there are several. QUANTUM_SELECT_MS after the last touch, the walk starts.
//   2. Walk: each ring's color shows how likely the particle is to be found there (a heat map: dark,
//      blue, purple, red, orange, pale yellow for the most likely). The outside pixel of each pad's ring
//      pulses green, so the wave still shows, and touching a pad measures the particle:
//      the wave collapses to one ring, picked at random by those probabilities.
//   3. Collapse: the measured ring flashes white and glows while the wave fades, and green comets
//      run into it around the rings, like the snakes, from where the wave was and from the touched pad. The pads'
//      rings pulse dimly in green, inviting a touch, and each touch sends more comets from its pad.
//      Once the phase has lasted QUANTUM_COLLAPSE_MS, and QUANTUM_COLLAPSE_SETTLE_MS have passed since
//      the last comet arrived and the last touch, the measured ring becomes the first selected ring
//      for the next walk.
// With no touches for QUANTUM_AUTO_MEASURE_MS, it measures by itself (0 turns this off).
//
// Included by the .ino after Patterns.h (it uses `touch`, `padRings`, `padMarkerPixel` and `connections`).

#pragma once

#define QUANTUM_SELECT_MS        2500
#define QUANTUM_COLLAPSE_MS      8000  // shortest time for touches to send comets
#define QUANTUM_COLLAPSE_SETTLE_MS 1500  // and the time after the last comet and touch before it ends
#define QUANTUM_PULSE_BPM          30  // pulses of the pads' rings, inviting a touch
#define QUANTUM_AUTO_MEASURE_MS 30000
#define QUANTUM_FLASH_MS          500
#define QUANTUM_COMET_MS           35  // time for a comet to move one pixel

// walk time per second: higher spreads the wave faster (about one ring every second at 0.4)
const float quantumSpeed = 0.4f;

// heat map range: probabilities at or below quantumMinProbability are dark, and at or above
// quantumMaxProbability are the hottest color (scaled logarithmically in between)
const float quantumMinProbability = 0.01f;
const float quantumMaxProbability = 0.35f;

// comets sent into the measured ring: from rings picked by the wave's probabilities when it's measured,
// and from a pad's ring for each touch
const uint8_t quantumWaveComets = 8;
const uint8_t quantumTouchComets = 3;

const uint8_t ringCount = NUM_LEDS / 12;
const uint8_t quantumMaxNeighbors = 6;
const uint8_t quantumMaxComets = 32;

DEFINE_GRADIENT_PALETTE(quantumHeat_gp) {
    0,   0,   0,   0,
   40,   0,   0,  90,
   90,  40,   0, 255,
  150, 200,   0, 180,
  200, 255,  20,   0,
  235, 255, 150,   0,
  255, 255, 255, 170
};

const CRGBPalette16 quantumHeatPalette = quantumHeat_gp;
const CRGB quantumSelectColor = CRGB(0, 255, 64);

struct Complex {
  float re, im;
};

// the graph: each ring's neighbors, the pixel (0-11) on the ring where each one touches it,
// and the pixel on the neighbor where it touches back
uint8_t quantumNeighborCount[ringCount];
uint8_t quantumNeighbors[ringCount][quantumMaxNeighbors];
uint8_t quantumNeighborPixels[ringCount][quantumMaxNeighbors];
uint8_t quantumNeighborFarPixels[ringCount][quantumMaxNeighbors];

// fewest edges between every two rings, which the comets follow
uint8_t quantumDistances[ringCount][ringCount];

Complex quantumAmplitudes[ringCount];
float quantumProbabilities[ringCount];

// probabilities at the edges of the 64 heat map steps, from quantumMinProbability to quantumMaxProbability
float quantumHeatSteps[65];

enum QuantumPhase : uint8_t { quantumSelecting, quantumWalking, quantumCollapsing };
QuantumPhase quantumPhase = quantumSelecting;
bool quantumSelected[ringCount];

uint32_t quantumTouchMillis = 0;  // last touch, or the last measurement
uint32_t quantumWalkMillis = 0;   // walk time last advanced to
uint32_t quantumFlashMillis = 0;
uint32_t quantumCollapseMillis = 0;  // when the last measurement started the collapse
uint8_t quantumMeasuredRing = 0;
bool quantumFlashing = false;

// comets run around the rings like the snakes, keeping their direction around each ring, and cross over
// to a neighbor that's closer to the measured ring wherever they pass one
struct QuantumComet {
  bool active;
  uint8_t delay;     // comet moves to wait before starting, to stagger them
  uint8_t ring;
  uint8_t pixel;     // 0-11 on the ring
  int8_t direction;  // +1 or -1 around the ring
};

QuantumComet quantumComets[quantumMaxComets];
CRGB quantumTrails[NUM_LEDS];       // the comets and their fading trails
CRGB quantumBackground[NUM_LEDS];   // the wave, selection or measured ring, eased toward each frame's colors
uint32_t quantumCometMillis = 0;
uint8_t quantumArrivalGlow = 0;     // the measured ring brightens as comets arrive

bool quantumPadTouched[touchPointCount];

void quantumSetup() {
  for (uint8_t i = 0; i < ARRAY_SIZE(connections); i++) {
    for (uint8_t end = 0; end < 2; end++) {
      uint8_t ring = connections[i][end] / 12;
      uint8_t n = quantumNeighborCount[ring]++;
      quantumNeighbors[ring][n] = connections[i][1 - end] / 12;
      quantumNeighborPixels[ring][n] = connections[i][end] % 12;
      quantumNeighborFarPixels[ring][n] = connections[i][1 - end] % 12;
    }
  }

  // breadth-first search from every ring
  for (uint8_t from = 0; from < ringCount; from++) {
    memset(quantumDistances[from], 255, ringCount);
    quantumDistances[from][from] = 0;
    uint8_t queue[ringCount];
    uint8_t head = 0, tail = 0;
    queue[tail++] = from;
    while (head < tail) {
      uint8_t r = queue[head++];
      for (uint8_t n = 0; n < quantumNeighborCount[r]; n++) {
        uint8_t next = quantumNeighbors[r][n];
        if (quantumDistances[from][next] == 255) {
          quantumDistances[from][next] = quantumDistances[from][r] + 1;
          queue[tail++] = next;
        }
      }
    }
  }

  for (uint8_t i = 0; i <= 64; i++) {
    quantumHeatSteps[i] = quantumMinProbability * powf(quantumMaxProbability / quantumMinProbability, i / 64.0f);
  }
}

void quantumUpdateProbabilities() {
  for (uint8_t r = 0; r < ringCount; r++) {
    quantumProbabilities[r] = quantumAmplitudes[r].re * quantumAmplitudes[r].re + quantumAmplitudes[r].im * quantumAmplitudes[r].im;
  }
}

// Schrödinger's equation with the adjacency matrix A as the Hamiltonian: d(amplitudes)/dt = -i A amplitudes
void quantumDerivative(const Complex* amplitudes, Complex* derivative) {
  for (uint8_t r = 0; r < ringCount; r++) {
    Complex sum = { 0, 0 };
    for (uint8_t n = 0; n < quantumNeighborCount[r]; n++) {
      sum.re += amplitudes[quantumNeighbors[r][n]].re;
      sum.im += amplitudes[quantumNeighbors[r][n]].im;
    }
    derivative[r] = { sum.im, -sum.re };
  }
}

// advances the walk by dt with a Runge-Kutta (RK4) step, then renormalizes to remove its small drift
void quantumEvolve(float dt) {
  Complex k1[ringCount], k2[ringCount], k3[ringCount], k4[ringCount], temp[ringCount];

  quantumDerivative(quantumAmplitudes, k1);
  for (uint8_t r = 0; r < ringCount; r++) temp[r] = { quantumAmplitudes[r].re + dt / 2 * k1[r].re, quantumAmplitudes[r].im + dt / 2 * k1[r].im };
  quantumDerivative(temp, k2);
  for (uint8_t r = 0; r < ringCount; r++) temp[r] = { quantumAmplitudes[r].re + dt / 2 * k2[r].re, quantumAmplitudes[r].im + dt / 2 * k2[r].im };
  quantumDerivative(temp, k3);
  for (uint8_t r = 0; r < ringCount; r++) temp[r] = { quantumAmplitudes[r].re + dt * k3[r].re, quantumAmplitudes[r].im + dt * k3[r].im };
  quantumDerivative(temp, k4);

  float total = 0;
  for (uint8_t r = 0; r < ringCount; r++) {
    quantumAmplitudes[r].re += dt / 6 * (k1[r].re + 2 * k2[r].re + 2 * k3[r].re + k4[r].re);
    quantumAmplitudes[r].im += dt / 6 * (k1[r].im + 2 * k2[r].im + 2 * k3[r].im + k4[r].im);
    total += quantumAmplitudes[r].re * quantumAmplitudes[r].re + quantumAmplitudes[r].im * quantumAmplitudes[r].im;
  }

  float norm = 1 / sqrtf(total);
  for (uint8_t r = 0; r < ringCount; r++) {
    quantumAmplitudes[r].re *= norm;
    quantumAmplitudes[r].im *= norm;
  }
}

// starts the walk from an equal superposition of the selected rings
void quantumStartWalk(uint32_t now) {
  uint8_t count = 0;
  for (uint8_t r = 0; r < ringCount; r++) count += quantumSelected[r];
  if (count == 0) return;

  float amplitude = 1 / sqrtf(count);
  for (uint8_t r = 0; r < ringCount; r++) quantumAmplitudes[r] = { quantumSelected[r] ? amplitude : 0, 0 };

  quantumPhase = quantumWalking;
  quantumWalkMillis = now;
}

// the neighbor touching the comet's ring at its pixel, if that neighbor is closer to the measured ring
// (its index in the ring's neighbor list), or -1
int8_t quantumCometExit(const QuantumComet& comet) {
  uint8_t distance = quantumDistances[comet.ring][quantumMeasuredRing];
  for (uint8_t n = 0; n < quantumNeighborCount[comet.ring]; n++) {
    if (quantumNeighborPixels[comet.ring][n] == comet.pixel &&
        quantumDistances[quantumNeighbors[comet.ring][n]][quantumMeasuredRing] < distance) {
      return n;
    }
  }
  return -1;
}

// sends a comet from a random pixel on the ring to the measured ring, starting after `delay` comet moves
void quantumLaunchComet(uint8_t ring, uint8_t delay) {
  if (ring == quantumMeasuredRing) return;

  for (uint8_t i = 0; i < quantumMaxComets; i++) {
    QuantumComet& comet = quantumComets[i];
    if (comet.active) continue;

    comet.active = true;
    comet.delay = delay;
    comet.ring = ring;
    comet.pixel = random8(12);
    comet.direction = random8(2) ? 1 : -1;
    return;
  }
}

// collapses the wave to one ring, picked at random with the probabilities shown, and sends comets into it
// from rings picked by the same probabilities, and from the touched pad's ring (if any)
void quantumMeasure(uint32_t now, int8_t touchedPad) {
  quantumUpdateProbabilities();

  float pick = random16() / 65536.0f;
  uint8_t ring = ringCount - 1;
  for (uint8_t r = 0; r < ringCount; r++) {
    pick -= quantumProbabilities[r];
    if (pick < 0) {
      ring = r;
      break;
    }
  }

  quantumMeasuredRing = ring;
  quantumPhase = quantumCollapsing;
  quantumCollapseMillis = now;
  quantumFlashMillis = now;
  quantumFlashing = true;
  quantumCometMillis = now;

  for (uint8_t i = 0; i < quantumWaveComets; i++) {
    float pick = random16() / 65536.0f;
    for (uint8_t r = 0; r < ringCount; r++) {
      pick -= quantumProbabilities[r];
      if (pick < 0) {
        quantumLaunchComet(r, random8(12));
        break;
      }
    }
  }

  if (touchedPad >= 0) quantumLaunchComet(padRings[touchedPad], 0);
}

// moves every comet one pixel and fades the trails
void quantumMoveComets() {
  fadeToBlackBy(quantumTrails, NUM_LEDS, 64);

  for (uint8_t i = 0; i < quantumMaxComets; i++) {
    QuantumComet& comet = quantumComets[i];
    if (!comet.active) continue;

    if (comet.delay > 0) {
      comet.delay--;
      continue;
    }

    int8_t exit = quantumCometExit(comet);

    if (exit >= 0) {
      // cross over to the neighbor, turning the other way around it so the path curves smoothly
      // from one ring onto the next, like a figure eight
      comet.pixel = quantumNeighborFarPixels[comet.ring][exit];
      comet.ring = quantumNeighbors[comet.ring][exit];
      comet.direction = -comet.direction;

      if (comet.ring == quantumMeasuredRing) {
        comet.active = false;
        quantumArrivalGlow = 255;
        quantumTrails[comet.ring * 12 + comet.pixel] = CRGB::White;
        continue;
      }
    } else {
      comet.pixel = (comet.pixel + 12 + comet.direction) % 12;
    }

    quantumTrails[comet.ring * 12 + comet.pixel] = quantumSelectColor;
  }
}

bool quantumCometsActive() {
  for (uint8_t i = 0; i < quantumMaxComets; i++) {
    if (quantumComets[i].active) return true;
  }
  return false;
}

void quantumTouch(uint32_t now) {
  for (uint8_t i = 0; i < touchPointCount; i++) {
    // a touch starts above 127 and ends below 64, so a reading near the threshold doesn't repeat it
    if (!quantumPadTouched[i] && touch[i] > 127) {
      quantumPadTouched[i] = true;

      if (quantumPhase == quantumWalking) {
        quantumMeasure(now, i);
      } else if (quantumPhase == quantumCollapsing) {
        // touching the measured ring's own pad just brightens it
        if (padRings[i] == quantumMeasuredRing) quantumArrivalGlow = 255;
        for (uint8_t c = 0; c < quantumTouchComets; c++) quantumLaunchComet(padRings[i], c * 4);
      } else {
        quantumSelected[padRings[i]] = true;
      }

      quantumTouchMillis = now;
    } else if (quantumPadTouched[i] && touch[i] < 64) {
      quantumPadTouched[i] = false;
    }
  }

  if (quantumPhase == quantumSelecting && now - quantumTouchMillis >= QUANTUM_SELECT_MS) {
    quantumStartWalk(now);
  }

  if (quantumPhase == quantumWalking && QUANTUM_AUTO_MEASURE_MS > 0 && now - quantumTouchMillis >= QUANTUM_AUTO_MEASURE_MS) {
    quantumMeasure(now, -1);
    quantumTouchMillis = now;
  }

  // the collapse ends after a while, once comets and touches have settled: the measured ring is where
  // the next walk starts from
  static uint32_t lastCometMillis = 0;
  if (quantumPhase == quantumCollapsing) {
    if (quantumCometsActive()) lastCometMillis = now;
    if (now - quantumCollapseMillis >= QUANTUM_COLLAPSE_MS && now - lastCometMillis >= QUANTUM_COLLAPSE_SETTLE_MS &&
        now - quantumTouchMillis >= QUANTUM_COLLAPSE_SETTLE_MS) {
      memset(quantumSelected, 0, sizeof(quantumSelected));
      quantumSelected[quantumMeasuredRing] = true;
      quantumPhase = quantumSelecting;
      quantumTouchMillis = now;
    }
  }
}

// heat map color for a probability
CRGB quantumHeatColor(float probability) {
  if (probability <= quantumHeatSteps[0]) return CRGB::Black;
  if (probability >= quantumHeatSteps[64]) return ColorFromPalette(quantumHeatPalette, 255);

  // binary search for the step, then interpolate within it
  uint8_t low = 0, high = 64;
  while (high - low > 1) {
    uint8_t middle = (low + high) / 2;
    if (probability < quantumHeatSteps[middle]) high = middle;
    else low = middle;
  }

  float within = (probability - quantumHeatSteps[low]) / (quantumHeatSteps[high] - quantumHeatSteps[low]);
  return ColorFromPalette(quantumHeatPalette, min(low * 4 + (uint8_t)(within * 4), 255));
}

// how much a neighboring ring shows on the pixels where it touches this one, by distance in pixels from
// the touching pixel, so the wave looks like it flows across from ring to ring
const float quantumNeighborWeights[3] = { 1.0f, 0.35f, 0.08f };

void quantumDrawWalk(CRGB* target) {
  quantumUpdateProbabilities();

  for (uint8_t r = 0; r < ringCount; r++) {
    float sums[12], weights[12];
    for (uint8_t k = 0; k < 12; k++) {
      sums[k] = quantumProbabilities[r];
      weights[k] = 1;
    }

    for (uint8_t n = 0; n < quantumNeighborCount[r]; n++) {
      float neighborProbability = quantumProbabilities[quantumNeighbors[r][n]];
      for (int8_t d = -2; d <= 2; d++) {
        uint8_t k = (quantumNeighborPixels[r][n] + d + 12) % 12;
        float weight = quantumNeighborWeights[abs(d)];
        sums[k] += weight * neighborProbability;
        weights[k] += weight;
      }
    }

    for (uint8_t k = 0; k < 12; k++) target[r * 12 + k] = quantumHeatColor(sums[k] / weights[k]);
  }
}

// how bright the pads' rings are in their pulse, which all the pads share
uint8_t quantumPadPulse(uint8_t lowest, uint8_t highest) {
  return beatsin8(QUANTUM_PULSE_BPM, lowest, highest);
}

// selected rings are solid green, and the other pads' rings pulse dimly, inviting a touch
void quantumDrawSelection(CRGB* target) {
  for (uint8_t r = 0; r < ringCount; r++) {
    for (uint8_t k = 0; k < 12; k++) target[r * 12 + k] = quantumSelected[r] ? quantumSelectColor : CRGB::Black;
  }

  for (uint8_t i = 0; i < touchPointCount; i++) {
    uint8_t ring = padRings[i];
    if (quantumSelected[ring]) continue;

    CRGB color = quantumSelectColor;
    color.nscale8_video(quantumPadPulse(8, 96));
    for (uint8_t k = 0; k < 12; k++) target[ring * 12 + k] = color;
  }
}

// the measured ring glows, pulsing gently and brightening as comets arrive, and the pads' rings pulse
// dimly together, inviting a touch to send more comets
void quantumDrawCollapse(CRGB* target) {
  fill_solid(target, NUM_LEDS, CRGB::Black);

  for (uint8_t i = 0; i < touchPointCount; i++) {
    CRGB color = quantumSelectColor;
    color.nscale8_video(quantumPadPulse(8, 96));
    for (uint8_t k = 0; k < 12; k++) target[padRings[i] * 12 + k] = color;
  }

  uint8_t level = qadd8(beatsin8(40, 120, 200), quantumArrivalGlow / 4);
  CRGB color = ColorFromPalette(quantumHeatPalette, 240, level);
  for (uint8_t k = 0; k < 12; k++) target[quantumMeasuredRing * 12 + k] = color;
}

// replaces the touch waves, so loop() runs this pattern on its own
void quantumWalk() {
  static bool started = false;
  static uint32_t lastFrameMillis = 0;
  uint32_t now = millis();

  if (!started) {
    started = true;
    quantumSetup();
    quantumSelected[padRings[random8(touchPointCount)]] = true;  // start from a random pad's ring
    quantumTouchMillis = now;
  }

  // coming back to this pattern: carry on from where it was, without catching up on the time away
  if (now - lastFrameMillis > 500) {
    quantumTouchMillis = now;
    quantumWalkMillis = now;
    quantumCometMillis = now;
    memcpy(quantumBackground, leds, sizeof(quantumBackground));
  }
  lastFrameMillis = now;

  quantumTouch(now);

  // comets move, and their trails fade, at a steady pace whatever the frame rate
  // (unless a slow frame left them more than a few moves behind)
  if (now - quantumCometMillis > 4 * QUANTUM_COMET_MS) quantumCometMillis = now - QUANTUM_COMET_MS;
  while (now - quantumCometMillis >= QUANTUM_COMET_MS) {
    quantumCometMillis += QUANTUM_COMET_MS;
    quantumMoveComets();
    quantumArrivalGlow = qsub8(quantumArrivalGlow, 16);
  }

  CRGB target[NUM_LEDS];
  uint8_t easing = 64;

  if (quantumPhase == quantumWalking) {
    // advance the walk by the time since the last frame, in steps of at most 0.05
    float dt = (now - quantumWalkMillis) * quantumSpeed / 1000;
    quantumWalkMillis = now;
    uint8_t steps = min((uint8_t)ceilf(dt / 0.05f), (uint8_t)20);
    for (uint8_t i = 0; i < steps; i++) quantumEvolve(dt / steps);

    quantumDrawWalk(target);
  } else if (quantumPhase == quantumCollapsing) {
    quantumDrawCollapse(target);
    easing = 12;  // the wave fades out more slowly, as the comets leave it
  } else {
    quantumDrawSelection(target);
  }

  // ease toward the new colors, which softens the changes between phases
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    nblend(quantumBackground[i], target[i], easing);
    leds[i] = quantumBackground[i] + quantumTrails[i];
  }

  // while walking, the outside pixel of each pad's ring pulses (on top of the wave, which still shows)
  if (quantumPhase == quantumWalking) {
    for (uint8_t i = 0; i < touchPointCount; i++) {
      CRGB color = quantumSelectColor;
      color.nscale8_video(quantumPadPulse(16, 192));
      leds[padRings[i] * 12 + padMarkerPixel] += color;
    }
  }

  // a measurement flashes its ring white
  if (quantumFlashing) {
    uint32_t elapsed = now - quantumFlashMillis;
    if (elapsed >= QUANTUM_FLASH_MS) {
      quantumFlashing = false;
    } else {
      uint8_t level = 255 - elapsed * 255 / QUANTUM_FLASH_MS;
      for (uint8_t k = 0; k < 12; k++) leds[quantumMeasuredRing * 12 + k] += CRGB(level, level, level);
    }
  }
}
