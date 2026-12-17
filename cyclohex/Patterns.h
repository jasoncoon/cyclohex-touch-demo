
// ColorWavesWithPalettes by Mark Kriegsman: https://gist.github.com/kriegsman/8281905786e8b2632aeb
// This function draws color waves with an ever-changing,
// widely-varying set of parameters, using a color palette.
void fillWithColorWaves(CRGB* ledarray, uint16_t numleds, CRGBPalette16& palette) {
  static uint16_t sPseudotime = 0;
  static uint16_t sLastMillis = 0;
  static uint16_t sHue16 = 0;

  // uint8_t sat8 = beatsin88( 87, 220, 250);
  uint8_t brightdepth = beatsin88( 341, 96, 224);
  uint16_t brightnessthetainc16 = beatsin88( 203, (25 * 256), (40 * 256));
  uint8_t msmultiplier = beatsin88(147, 23, 60);

  uint16_t hue16 = sHue16;//gHue * 256;
  uint16_t hueinc16 = beatsin88(113, 300, 1500);

  uint16_t ms = millis();
  uint16_t deltams = ms - sLastMillis ;
  sLastMillis  = ms;
  sPseudotime += deltams * msmultiplier;
  sHue16 += deltams * beatsin88( 400, 5, 9);
  uint16_t brightnesstheta16 = sPseudotime;

  for ( uint16_t i = 0 ; i < numleds; i++) {
    hue16 += hueinc16;
    uint8_t hue8 = hue16 / 256;
    uint16_t h16_128 = hue16 >> 7;
    if ( h16_128 & 0x100) {
      hue8 = 255 - (h16_128 >> 1);
    } else {
      hue8 = h16_128 >> 1;
    }

    brightnesstheta16 += brightnessthetainc16;
    uint16_t b16 = sin16( brightnesstheta16  ) + 32768;

    uint16_t bri16 = (uint32_t)((uint32_t)b16 * (uint32_t)b16) / 65536;
    uint8_t bri8 = (uint32_t)(((uint32_t)bri16) * brightdepth) / 65536;
    bri8 += (255 - brightdepth);

    uint8_t index = hue8;
    //index = triwave8( index);
    index = scale8( index, 240);

    CRGB newcolor = ColorFromPalette( palette, index, bri8);

    uint16_t pixelnumber = i;

    pixelnumber = (numleds - 1) - pixelnumber;

    nblend(ledarray[pixelnumber], newcolor, 128);
  }
}

void colorWaves() {
  fillWithColorWaves(leds, NUM_LEDS, gCurrentPalette);
}

// Pride2015 by Mark Kriegsman: https://gist.github.com/kriegsman/964de772d64c502760e5
// This function draws rainbows with an ever-changing,
// widely-varying set of parameters.
void pride()
{
  static uint16_t sPseudotime = 0;
  static uint16_t sLastMillis = 0;
  static uint16_t sHue16 = 0;

  // uint8_t sat8 = beatsin88( 87, 220, 250);
  uint8_t sat8 = beatsin88( 43.5, 220, 250);
  // uint8_t brightdepth = beatsin88( 341, 96, 224);
  uint8_t brightdepth = beatsin88(171, 96, 224);
  // uint16_t brightnessthetainc16 = beatsin88( 203, (25 * 256), (40 * 256));
  uint16_t brightnessthetainc16 = beatsin88( 102, (25 * 256), (40 * 256));
  // uint8_t msmultiplier = beatsin88(147, 23, 60);
  uint8_t msmultiplier = beatsin88(74, 23, 60);

  uint16_t hue16 = sHue16;//gHue * 256;
  // uint16_t hueinc16 = beatsin88(113, 1, 3000);
  uint16_t hueinc16 = beatsin88(57, 1, 128);

  uint16_t ms = millis();
  uint16_t deltams = ms - sLastMillis ;
  sLastMillis  = ms;
  sPseudotime += deltams * msmultiplier;
  // sHue16 += deltams * beatsin88( 400, 5, 9);
  sHue16 += deltams * beatsin88( 200, 5, 9);
  uint16_t brightnesstheta16 = sPseudotime;

  for ( uint16_t i = 0 ; i < NUM_LEDS; i++) {
    hue16 += hueinc16;
    uint8_t hue8 = hue16 / 256;

    brightnesstheta16  += brightnessthetainc16;
    uint16_t b16 = sin16( brightnesstheta16  ) + 32768;

    uint16_t bri16 = (uint32_t)((uint32_t)b16 * (uint32_t)b16) / 65536;
    uint8_t bri8 = (uint32_t)(((uint32_t)bri16) * brightdepth) / 65536;
    bri8 += (255 - brightdepth);

    CRGB newcolor = CHSV( hue8, sat8, bri8);

    uint16_t pixelnumber = (NUM_LEDS - 1) - i;

    nblend( leds[pixelnumber], newcolor, 64);
  }
}

void outwardPalettes() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = ColorFromPalette(gCurrentPalette, radius[i] - hue);
  }
}

void rotatingPalettes() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = ColorFromPalette(gCurrentPalette, angles[i] - hue);
  }
}

void outwardRainbow() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = CHSV(radius[i] - hue, 255, 255);
  }
}

void rotatingRainbow() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = CHSV(angles[i] - hue, 255, 255);
  }
}

// Snakes: one snake per touch pad, each running around a ring and now and then
// jumping to a neighboring ring. Touching a pad shows or hides its snake.
const uint8_t snakeCount = 6;
static_assert(snakeCount <= ARRAY_SIZE(touchPads), "each snake needs a touch pad");

bool snakeVisible[snakeCount] = { false, true, false, false, false, true };
uint8_t snakeDebounce[snakeCount] = { 0, 0, 0, 0, 0, 0 };
uint8_t currentRings[snakeCount] = { 17, 15, 13, 11, 9, 7 };
// the ring around each touch pad (pads 0-5 sit in the middle of these rings); each snake starts on its pad's ring
const uint8_t padRings[snakeCount] = { 17, 15, 13, 11, 9, 7 };
uint8_t snakeHues[snakeCount] = { 192, 160, 128, 96, 64, 0 };

// pixel 6 of each pad's ring is the one on the outside, farthest from the middle of the board
const uint8_t padMarkerPixel = 6;

void touchSnakes() {
  for (uint8_t i = 0; i < snakeCount; i++) {
    if (snakeDebounce[i] > 0) snakeDebounce[i] = snakeDebounce[i] - 1;

    if (touch[i] > 127 && snakeDebounce[i] == 0) {
      snakeVisible[i] = !snakeVisible[i];
      currentRings[i] = padRings[i];
      snakeDebounce[i] = 64;
    }
  }
}

void drawSnakes()
{
  static int8_t directions[snakeCount] = { -1, 1, -1, 1, -1, 1 };
  static int8_t currentRingPixels[snakeCount] = { 0, 0, 0, 0, 0, 0 };
  static uint32_t lastJumpMilliss[snakeCount] = { 0, 0, 0, 0, 0, 0 };

  fadeToBlackBy(leds, NUM_LEDS, 4);

  // one full-brightness pixel on the outside of each pad's ring, in its snake's color, to show where to touch
  // (|= keeps the brighter of each channel, so a snake passing over still shows)
  for (uint8_t snakeIndex = 0; snakeIndex < snakeCount; snakeIndex++) {
    leds[padRings[snakeIndex] * 12 + padMarkerPixel] |= CHSV(snakeHues[snakeIndex], 255, 255);
  }

  bool move = false;

  EVERY_N_MILLIS(30) { move = true; }

  for (uint8_t snakeIndex = 0; snakeIndex < snakeCount; snakeIndex++)
  {
    if (!snakeVisible[snakeIndex]) continue;

    int8_t direction = directions[snakeIndex];
    uint8_t currentRing = currentRings[snakeIndex];
    int8_t currentRingPixel = currentRingPixels[snakeIndex];
    uint32_t lastJumpMillis = lastJumpMilliss[snakeIndex];

    uint8_t currentIndex = currentRing * 12 + currentRingPixel;

    if (direction == 0) direction = 1;

    if (move) {
      bool jumped = false;

      if (random8() > 128 && millis() - lastJumpMillis > 250)
      { // jump occasionally, but not too often
        // find jump point
        uint8_t newIndex = NUM_LEDS;

        for (uint8_t i = 0; i < ARRAY_SIZE(connections); i++)
        {
          if (connections[i][0] == currentIndex)
          {
            newIndex = connections[i][1];
            jumped = true;
            break;
          }
          else if (connections[i][1] == currentIndex)
          {
            newIndex = connections[i][0];
            jumped = true;
            break;
          }
        }

        if (jumped)
        {
          currentRing = newIndex / 12;
          currentRingPixel = newIndex % 12;
          lastJumpMillis = millis();
          direction *= -1; // flip direction every jump
        }
      }

      if (!jumped)
      {
        currentRingPixel += direction;
        if (currentRingPixel > 11)
          currentRingPixel = 0;
        if (currentRingPixel < 0)
          currentRingPixel = 11;
      }

      currentIndex = currentRing * 12 + currentRingPixel;
    }

    // leds[currentIndex] += ColorFromPalette(gCurrentPalette, beat8(speed));
    leds[currentIndex] += CHSV(snakeHues[snakeIndex], 255, 255);

    directions[snakeIndex] = direction;
    currentRings[snakeIndex] = currentRing;
    currentRingPixels[snakeIndex] = currentRingPixel;
    lastJumpMilliss[snakeIndex] = lastJumpMillis;
  }
}

// snakes replace the touch waves, so loop() runs this pattern on its own
void snakes() {
  touchSnakes();
  drawSnakes();
}
