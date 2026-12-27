#include "digits.h"
#include <cassert>
#include <cstring>
#include <set>
#include <string>

std::string drawn(uint8_t number) {
  uint8_t rows[8];
  twoDigits(number, rows);
  std::string out;
  for (uint8_t row : rows) {
    for (int x = 0; x < 8; x++) out += row & (0x80 >> x) ? '#' : '.';
    out += '\n';
  }
  return out;
}

int main() {
  assert(drawn(14) ==
         "........\n"
         "..#..#.#\n"
         ".##..#.#\n"
         "..#..#.#\n"
         "..#..###\n"
         "..#....#\n"
         "..#....#\n"
         ".###...#\n");
  assert(drawn(20) ==
         "........\n"
         ".###.###\n"
         "...#.#.#\n"
         "...#.#.#\n"
         ".###.#.#\n"
         ".#...#.#\n"
         ".#...#.#\n"
         ".###.###\n");

  // Each number looks different, and leaves the edge and the gap dark.
  std::set<std::string> seen;
  for (int n = 10; n <= 99; n++) {
    const std::string picture = drawn(n);
    assert(seen.insert(picture).second);
    for (int y = 0; y < 8; y++) assert(picture[y * 9] == '.' && picture[y * 9 + 4] == '.');
    assert(picture.substr(0, 8) == "........");
  }
}
