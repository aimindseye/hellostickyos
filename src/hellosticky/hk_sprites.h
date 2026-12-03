#pragma once
#include <cstdint>

#ifdef ARDUINO
  #include <pgmspace.h>
#else
  #ifndef PROGMEM
    #define PROGMEM
  #endif
  #ifndef pgm_read_byte
    #define pgm_read_byte(addr) (*(const uint8_t *)(addr))
  #endif
#endif

namespace hellosticky {

struct Sprite1Bit {
  uint8_t width;
  uint8_t height;
  const uint8_t* data;
};

// 16x12 Signature Bow (quest badge, menu dividers, status bar)
static const uint8_t kBow16x12Data[] PROGMEM = {
  0x00, 0x00, // ................
  0x38, 0x1C, // ..###......###..
  0x7C, 0x3E, // .#####....#####.
  0xFE, 0x7F, // #######..#######
  0xFF, 0xFF, // ################
  0xDF, 0xFB, // ##.##########.##
  0xDF, 0xFB, // ##.##########.##
  0xFF, 0xFF, // ################
  0xFE, 0x7F, // #######..#######
  0x7C, 0x3E, // .#####....#####.
  0x38, 0x1C, // ..###......###..
  0x00, 0x00  // ................
};
static constexpr Sprite1Bit kSpriteBow = {16, 12, kBow16x12Data};

// 12x12 Pixel Star (2 bytes per row, upper 12 bits used)
static const uint8_t kStar12x12Data[] PROGMEM = {
  0x04, 0x00, // .....#......
  0x04, 0x00, // .....#......
  0x0E, 0x00, // ....###.....
  0xFF, 0xE0, // ###########.
  0x3F, 0x80, // ..#######...
  0x1F, 0x00, // ...#####....
  0x1F, 0x00, // ...#####....
  0x3B, 0x80, // ..###.###...
  0x71, 0xC0, // .###...###..
  0x60, 0xC0, // .##.....##..
  0x40, 0x40, // .#.......#..
  0x00, 0x00  // ............
};
static constexpr Sprite1Bit kSpriteStar = {12, 12, kStar12x12Data};

// 12x12 Sweet Apple
static const uint8_t kApple12x12Data[] PROGMEM = {
  0x03, 0x00, // ......##....
  0x04, 0x00, // .....#......
  0x39, 0xC0, // ..###..###..
  0x7F, 0xE0, // .##########.
  0xDF, 0xF0, // ##.#########
  0xDF, 0xF0, // ##.#########
  0xFF, 0xF0, // ############
  0xFF, 0xF0, // ############
  0x7F, 0xE0, // .##########.
  0x3F, 0xC0, // ..########..
  0x1E, 0x80, // ...####.#...
  0x00, 0x00  // ............
};
static constexpr Sprite1Bit kSpriteApple = {12, 12, kApple12x12Data};

// 12x12 Pixel Heart
static const uint8_t kHeart12x12Data[] PROGMEM = {
  0x00, 0x00,
  0x38, 0xE0, // ..###...###.
  0x7D, 0xF0, // .#####.#####
  0xFF, 0xF0, // ############
  0xFF, 0xF0, // ############
  0xFF, 0xF0, // ############
  0x7F, 0xE0, // .##########.
  0x3F, 0xC0, // ..########..
  0x1F, 0x80, // ...######...
  0x0F, 0x00, // ....####....
  0x06, 0x00, // .....##.....
  0x00, 0x00
};
static constexpr Sprite1Bit kSpriteHeart = {12, 12, kHeart12x12Data};

// 12x12 Milk Bottle
static const uint8_t kMilk12x12Data[] PROGMEM = {
  0x1F, 0x00, // ...#####....
  0x1F, 0x00, // ...#####....
  0x0E, 0x00, // ....###.....
  0x1F, 0x00, // ...#####....
  0x3F, 0x80, // ..#######...
  0x30, 0x80, // ..##...##...
  0x30, 0x80, // ..##...##...
  0x30, 0x80, // ..##...##...
  0x3F, 0x80, // ..#######...
  0x3F, 0x80, // ..#######...
  0x1F, 0x00, // ...#####....
  0x00, 0x00
};
static constexpr Sprite1Bit kSpriteMilk = {12, 12, kMilk12x12Data};

// 16x16 Padlock (Games Shelf Gatekeeper)
static const uint8_t kLock16x16Data[] PROGMEM = {
  0x03, 0xC0, 0x07, 0xE0, 0x0C, 0x30, 0x0C, 0x30,
  0x0C, 0x30, 0x0C, 0x30, 0x3F, 0xFC, 0x7F, 0xFE,
  0x7F, 0xFE, 0x7E, 0x7E, 0x7E, 0x7E, 0x7F, 0xFE,
  0x7E, 0x7E, 0x7F, 0xFE, 0x3F, 0xFC, 0x00, 0x00
};
static constexpr Sprite1Bit kSpriteLock = {16, 16, kLock16x16Data};

}  // namespace hellosticky