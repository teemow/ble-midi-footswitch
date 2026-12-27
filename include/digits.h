#pragma once

#include <stdint.h>

// A number from 10 to 99 on the 8x8 matrix: two digits of 3x7 dots, as high as
// the font that draws one. Rows from the top, the leftmost column in bit 7. The
// first row and column stay dark.
inline void twoDigits(uint8_t number, uint8_t (&rows)[8]) {
  static const uint8_t kDigits[10][7] = {
      {7, 5, 5, 5, 5, 5, 7},  // 0
      {2, 6, 2, 2, 2, 2, 7},  // 1
      {7, 1, 1, 7, 4, 4, 7},  // 2
      {7, 1, 1, 7, 1, 1, 7},  // 3
      {5, 5, 5, 7, 1, 1, 1},  // 4
      {7, 4, 4, 7, 1, 1, 7},  // 5
      {7, 4, 4, 7, 5, 5, 7},  // 6
      {7, 1, 1, 1, 1, 1, 1},  // 7
      {7, 5, 5, 7, 5, 5, 7},  // 8
      {7, 5, 5, 7, 1, 1, 7},  // 9
  };
  rows[0] = 0;
  for (int y = 0; y < 7; y++) {
    rows[y + 1] = kDigits[number / 10 % 10][y] << 4 | kDigits[number % 10][y];
  }
}
