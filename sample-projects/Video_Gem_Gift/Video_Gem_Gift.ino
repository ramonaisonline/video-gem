// Video Gem by Ramona Sharples aka RMNA for Gray Area workshop
// Example code adapted from tutorials by Adafruit
// Uses a double-buffered 8-bit Adafruit_GFX-compatible framebuffer for PicoDVI.
// Animates without redraw flicker. Requires Adafruit_GFX >= 1.11.4.

#include <PicoDVI.h>
#include <math.h>
#include "Adafruit_Keypad.h"
#include <Arduino.h>
#include "bitmaps.h"
#include "lfo.h"
#include <Fonts/FreeSerifItalic12pt7b.h>
#include <avr/pgmspace.h>

// These are some convenient values that we'll use in drawing routines later
#define W 320
#define H 240
#define HALFW 160
#define HALFH 120

// The pins the pots are connected to
#define POT_A_PIN A0
#define POT_B_PIN A1
#define POT_C_PIN A2
#define POT_D_PIN A3
#define MUX_CTRL_0 24
#define MUX_CTRL_1 25

// The number of rows and columns in the keypad
#define ROWS 4
#define COLS 4

// Declare a 320x240 8-bit (color-paletted) framebuffer
// Second argument ('true' here) enables double-buffering for flicker-free animation. 
// Third argument is a hardware configuration for Adafruit Feather RP2040 DVI.
DVIGFX8 display(DVI_RES_320x240p60, true, adafruit_feather_dvi_cfg);

const char subject_0[] PROGMEM = "YOU";
const char subject_1[] PROGMEM = "WE";
const char subject_2[] PROGMEM = "THEY";
const char subject_3[] PROGMEM = "NATURE";
const char subject_4[] PROGMEM = "MACHINE";
const char subject_5[] PROGMEM = "PEOPLE";
const char subject_6[] PROGMEM = "UNIVERSE";
const char subject_7[] PROGMEM = "AI";
const char subject_8[] PROGMEM = "ROBOTS";
const char subject_9[] PROGMEM = "MAGIC";
const char subject_10[] PROGMEM = "VIDEO";

const char verb_0[] PROGMEM = "MAKE";
const char verb_1[] PROGMEM = "LIKE";
const char verb_2[] PROGMEM = "PROMISE";
const char verb_3[] PROGMEM = "IMAGINE";
const char verb_4[] PROGMEM = "REALIZE";
const char verb_5[] PROGMEM = "FIND";
const char verb_6[] PROGMEM = "INVENT";
const char verb_7[] PROGMEM = "SAVE";
const char verb_8[] PROGMEM = "BECOME";
const char verb_9[] PROGMEM = "DISCOVER";

const char object_0[] PROGMEM = "THIS";
const char object_1[] PROGMEM = "US";
const char object_2[] PROGMEM = "LOVE";
const char object_3[] PROGMEM = "MUSIC";
const char object_4[] PROGMEM = "ART";
const char object_5[] PROGMEM = "DANCING";
const char object_6[] PROGMEM = "LIFE";
const char object_7[] PROGMEM = "MACHINE";
const char object_8[] PROGMEM = "FUTURE";
const char object_9[] PROGMEM = "EARTH";

const char *const SUBJECT_TABLE[] PROGMEM = {subject_0, subject_1, subject_2, subject_3, subject_4, subject_5, subject_6, subject_7, subject_8, subject_9, subject_10};
const char *const VERB_TABLE[] PROGMEM = {verb_0, verb_1, verb_2, verb_3, verb_4, verb_5, verb_6, verb_7, verb_8, verb_9};
const char *const OBJECT_TABLE[] PROGMEM = {object_0, object_1, object_2, object_3, object_4, object_5, object_6, object_7, object_8, object_9};

char SUBJECT_BUFFER[10];
char VERB_BUFFER[10];
char OBJECT_BUFFER[10];

// a keymap for the keypad - we'll use these numbers to identify the keys later
int keys[ROWS][COLS] = {
  {0, 1, 2, 3},
  {4, 5, 6, 7},
  {8, 9, 10, 11},
  {12, 13, 14, 15}
};
uint8_t rowPins[ROWS] = {13, 12, 11, 0};    // Connect to the row pinouts of the keypad
uint8_t colPins[COLS] = {10, 9, 6, 5};      // Connect to the column pinouts of the keypad
bool keysPressed[ROWS * COLS] = {false};    // Tracks which keys are held down
long keypressTimes[ROWS * COLS] = {0};      // Tracks when each key went down
int longPressThreshold = 300;               // ms

Adafruit_Keypad keypad = Adafruit_Keypad( makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// set up the variables we'll use to track the potentiometers
// this first one stores all the potentiometer values
int pots[16] = {0};
// these two track our update cycle - we check them about 60 times per second
int potIntervalMS = 16;
long nextPotUpdateTime = 0;
bool potsUpdated = false;

// these variables are used for switching the active video art function
int layers = 12;
int activeLayer = 0;
bool showDebug = false;

// these variables are used for generating + tracking color palettes
int previousActivePalette = 0;
int activePalette = 0;

// these variables are used for tracking FX
bool activatedAnyFX = false;
int activeFX = 0;
bool fxActive[11] = {false};

// these variables are for tracking the LFOs
const int numLFOs = 4;
LFO lfos[numLFOs];

// This code runs once, and is for initializing things
void setup() {
  // Blink LED if insufficient RAM
  if (!display.begin()) {
    pinMode(LED_BUILTIN, OUTPUT);
    for (;;) digitalWrite(LED_BUILTIN, (millis() / 500) & 1);
  }

  // Start keypad monitoring
  keypad.begin();

  // Prepare our control pins to set multiplexer channels
  pinMode(MUX_CTRL_0, OUTPUT);
  pinMode(MUX_CTRL_1, OUTPUT);

  // Set a grayscale palette
  setGrayscalePalette();
  // ...and sync it to both framebuffers
  display.swap(false, true);
}

void loop() {
  // Update our input controls!
  keypad.tick();
  handleKeypad();

  // Update the LFOs
  for (int i = 0; i < numLFOs; i++) {
    lfos[i].update();
  }

  // Update potentiometers... and the color palettes, which use them 
  if (millis() > nextPotUpdateTime) {
    updatePots();
    nextPotUpdateTime = millis() + potIntervalMS;

    if (potsUpdated || previousActivePalette != activePalette || activatedAnyFX) {
      switch(activePalette) {
        case 0:
          setGrayscalePalette();
          break;
        case 1:
          setFourColorPalette();
          break;
        case 2:
          setGradientPalette();
          break;
        case 3:
          setWavePalette();
          break;
        default:
          break;
      }
      // These are FX that modify the color palette, so we call them here
      if (activatedAnyFX) {

        switch(activeFX) {
          case 7:
            invert();
            break;
          case 8:
            reverse();
            break;
          case 9:
            wipe();
            break;
          case 10:
            dropouts();
            break;
          default:
            break;
        }
      }
      // Because we're doing this here, we don't need to do it in the palettes.ino functions
      // unlike in previous example projects!
      display.swap(false, true);
    }
  }

  // Do any "Pre FX" before drawing the new frame
  if (activatedAnyFX == true) {
    switch(activeFX) {
      case 0:
        cutFade();
        break;
      case 1:
        cutFadeVertical();
        break;
      case 2:
        descend();
        break;
      case 3:
        ascend();
        break;
      default:
        // Do nothing
        break;
    }
  }

  // Draw stuff! Conditionally show debug screen, otherwise normal drawing
  if (showDebug == false) {
    switch(activeLayer) {
      // This is where you should pick your pattern drawing functions and
      // put them in slots! The inputs.ino file sets the activeLayer based
      // on which buttons get pressed. Add new drawing functions in the
      // layers.ino file!
      // For example, orbitingCircles() is under case 0, so that will run
      // when you press button 0.
      
      case 0:
        randomGlyphs();
        break;
      case 1:
        tiles();
        break;
      case 2:
        twistingLines();
        break;
      case 3:
        nestedRectGrid();
        break;
      case 4:
        wobblyLines();
        break;
      case 5:
        drawText();
        break;
      case 6:
        polygonGrid();
        break;
      case 7:
        expandingCircles();
        break;
      case 8:
        gradientGrid();
        break;
      case 9:
        reflectedRects();
        break;
      case 10:
        bloom();
        break;
      default:
        drawBackground();
        break;
    }
  }
  else {
    drawBackground();
    drawDebugScreen();
  }

  // Do any "Post FX" after drawing the new frame
  if (activatedAnyFX == true) {
    switch(activeFX) {
      case 4:
        mirrorHorizontally();
        break;
      case 5:
        mirrorVertically();
        break;
      case 6:
        mirrorQuad();
        break;
      default:
        // Do nothing
        break;
    }
  }

  // Swap front/back buffers
  // 1st parameter: copy framebuffer contents (usually should)
  // 2nd parameter: copy color palette contents (usually no need to)
  display.swap(true, true);
}