// All words in the demo. Characters: ASCII 32..90 (upper case).
// Big text (greetings, PRESENTS) fits 20 characters per line, boot text 38.
#pragma once
#define TITLE "PHOSPHOR"
static const char *const BOOT[] = {
    "PHOSPHOR SYSTEM ROM",
    "",
    "MEMORY       65536 BYTES OK",
    "PIXELS       SOFTWARE",
    "SOUND        SOFTWARE",
    "GPU          NOT FOUND, NOT NEEDED",
    "",
    "RUN \"PHOSPHOR\"",
};
#define SCROLLER                                                             \
  "WELCOME TO PHOSPHOR ...  EVERY PIXEL AND EVERY SAMPLE IS COMPUTED BY ONE " \
  "WASM FILE SMALLER THAN 64K ...  NO GPU, NO SAMPLES, NO MERCY ...  "        \
  "STAY WITH US UNTIL THE TUBE GETS TOO SMALL ..."
static const char *const GREETS[] = {
    "GREETINGS TO", "",
    "CONSPIRACY", "FARBRAUSCH", "ASD", "FAIRLIGHT", "FUTURE CREW", "KEWLERS",
    "HAUJOBB", "EXCEED", "LOGICOMA", "MERCURY", "CTRL-ALT-TEST", "TBC", "",
    "AND ALL WHO STILL", "COUNT BYTES",
};
#define PRESENTS "PURE SOFTWARE 64K"
#define CAPTION_CITY TITLE
#define CAPTION_CITY2 "THE SIGNAL GOT OUT"
