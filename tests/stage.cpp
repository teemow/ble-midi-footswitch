#include "stage.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
#include <vector>

using stage::Song;
using stage::Stage;
using stage::Why;
using Bytes = std::vector<uint8_t>;

Bytes message(std::initializer_list<uint8_t> body) {
  Bytes m = {0xF0, 0x7D, 0x54, 0x46};
  m.insert(m.end(), body);
  m.push_back(0xF7);
  return m;
}

// As the pedal takes it: through the reader, byte by byte.
Why send(Stage &pedal, const Bytes &m, uint64_t now = 0) {
  static stage::Reader reader;
  Why why = stage::Nothing;
  for (uint8_t byte : m) {
    if (reader.add(byte)) why = pedal.receive(reader.message(), reader.size(), now);
  }
  return why;
}

Bytes state(const Stage &pedal, Why why, uint64_t now = 0) {
  stage::State out;
  pedal.state(why, now, out);
  return Bytes(out, out + sizeof out);
}

// A set whose song at place i is program 10 + i on channel i % 16, number i + 1.
Why sendSet(Stage &pedal, uint8_t id, uint8_t count) {
  assert(send(pedal, message({0x01, 0, id, count})) == stage::Nothing);
  uint8_t check = 0;
  for (uint8_t i = 0; i < count; i++) {
    const uint8_t channel = i % 16, program = 10 + i, number = i + 1;
    check ^= i ^ channel ^ program ^ number;
    assert(send(pedal, message({0x02, i, channel, program, number})) == stage::Nothing);
  }
  return send(pedal, message({0x03, check}));
}

Stage withSet(uint8_t count, uint8_t place) {
  Stage pedal;
  assert(sendSet(pedal, 1, count) == stage::SetTaken);
  // Long before the presses of a test, so AUM is done loading.
  assert(send(pedal, message({0x05, place, 1}), 0u - stage::kLoadingMs) == stage::Told);
  return pedal;
}

void fresh() {
  Stage pedal;
  assert(pedal.number() == 0 && pedal.place() == stage::kNone);
  assert(!pedal.step(1, true, 0) && !pedal.step(-1, true, 0));
  assert(send(pedal, message({0x04})) == stage::Asked);
  assert(state(pedal, stage::Asked) == message({0x41, 2, 0, 0, 0, 0x7F, 0, 0x7F, 0x7F}));
}

// Back and forth through five songs, a hold too many at both ends.
void walk() {
  Stage pedal = withSet(5, 0);
  uint32_t now = 0;
  assert(pedal.number() == 1);
  assert(!pedal.step(-1, true, now) && pedal.number() == 1);
  for (int i = 1; i < 5; i++, now += stage::kLoadingMs) {
    const Song *song = pedal.step(1, true, now);
    assert(song && song->channel == i && song->program == 10 + i);
    assert(pedal.number() == i + 1 && pedal.place() == i);
  }
  assert(!pedal.step(1, true, now) && pedal.number() == 5);
  // Nothing happened there, so the way back is free at once.
  for (int i = 3; i >= 0; i--, now += stage::kLoadingMs) {
    const Song *song = pedal.step(-1, true, now);
    assert(song && song->program == 10 + i && pedal.number() == i + 1);
  }
}

void whileLoading() {
  Stage pedal = withSet(5, 0);
  assert(pedal.step(1, true, 1000));
  assert(!pedal.step(1, true, 1800) && !pedal.step(-1, true, 15999) && pedal.place() == 1);
  // A hold in that time doesn't make it longer.
  assert(pedal.step(1, true, 16000) && pedal.place() == 2);

  // A song opened by a finger loads just as long.
  assert(send(pedal, message({0x05, 4, 1}), 40000) == stage::Told);
  assert(pedal.number() == 5 && !pedal.step(-1, true, 54999) && pedal.step(-1, true, 55000));

  // A new set doesn't end the time either: AUM still loads.
  assert(sendSet(pedal, 1, 5) == stage::SetTaken);
  assert(pedal.place() == 3 && !pedal.step(1, true, 69999) && pedal.step(1, true, 70000));
}

void notConnected() {
  Stage pedal = withSet(5, 2);
  assert(!pedal.step(1, false, 0) && !pedal.step(-1, false, 0) && pedal.place() == 2);
  // It didn't count, so there is nothing to wait for.
  assert(pedal.step(1, true, 1));
}

void toldByTheHost() {
  Stage pedal = withSet(5, 2);
  assert(state(pedal, stage::Told) == message({0x41, 2, 0, 1, 5, 2, 4, 0x7F, 0x7F}));

  // No song of the set, said as 7F or as a place the set doesn't have.
  for (uint8_t place : {0x7F, 5}) {
    assert(send(pedal, message({0x05, 2, 1})) == stage::Told && pedal.number() == 3);
    assert(send(pedal, message({0x05, place, 1})) == stage::Told);
    assert(pedal.place() == stage::kNone && pedal.number() == 0);
    assert(!pedal.step(1, true, 100000));
  }

  // Neither of the two ways to say it.
  assert(send(pedal, message({0x05, 2})) == stage::Nothing);
  assert(send(pedal, message({0x05, 2, 2})) == stage::Nothing);
  assert(pedal.place() == stage::kNone);
}

// How long ago the foot opened a song: only its steps count.
void ago() {
  Stage pedal = withSet(5, 2);
  const auto says = [&](uint64_t now, uint8_t high, uint8_t low) {
    const Bytes s = state(pedal, stage::Asked, now);
    return s[11] == high && s[12] == low;
  };
  assert(says(100000, 0x7F, 0x7F));
  assert(pedal.step(1, true, 100000));
  assert(state(pedal, stage::ByFoot, 100000) == message({0x41, 2, 0, 1, 5, 3, 1, 0, 0}));
  assert(says(100999, 0, 0) && says(101000, 0, 1) && says(100000 + 300 * 1000, 2, 44));

  // Neither a hold that leads nowhere, nor the host, nor a new set.
  assert(!pedal.step(1, true, 110000) && says(110000, 0, 10));
  assert(send(pedal, message({0x05, 1, 1}), 120000) == stage::Told && says(120000, 0, 20));
  assert(sendSet(pedal, 2, 3) == stage::SetTaken && says(130000, 0, 30));

  // It ends at 16382, and stays there when millis() starts over.
  assert(says(100000 + 16381 * 1000, 0x7F, 0x7D) && says(100000 + 16382 * 1000, 0x7F, 0x7E));
  assert(says(100000 + 16383 * 1000, 0x7F, 0x7E));
  assert(says(100000 + (1ull << 32) + 3000, 0x7F, 0x7E));

  // Switched off and on: the time is gone, the place is not.
  assert(send(pedal, message({0x05, 1, 0}), 130000) == stage::Told);
  Stage again;
  again.restore(pedal.set(), pedal.set().size(), pedal.place());
  assert(state(again, stage::Asked, 5000) == message({0x41, 2, 0, 2, 3, 1, 0, 0x7F, 0x7F}));

  // A step just before millis() starts over.
  const uint64_t over = 1ull << 32;
  assert(again.step(1, true, over - 1000));
  assert(state(again, stage::Asked, over + 4000) == message({0x41, 2, 0, 2, 3, 2, 0, 0, 5}));
  assert(!again.step(-1, true, over + 13999) && again.step(-1, true, over + 14000));
}

// The order of the set was changed while its song is on: a new set, and the
// place of the song in it. Nothing loads, so the next hold counts at once.
void placed() {
  Stage pedal = withSet(5, 2);
  assert(sendSet(pedal, 2, 5) == stage::SetTaken && !pedal.step(1, true, 1000));
  assert(send(pedal, message({0x05, 0, 0}), 1000) == stage::Told && pedal.number() == 1);
  assert(pedal.step(1, true, 1001) && pedal.number() == 2);

  // It doesn't cut short the 15 s of a song that does load.
  assert(send(pedal, message({0x05, 3, 0}), 2000) == stage::Told);
  assert(!pedal.step(1, true, 1001 + stage::kLoadingMs - 1) && pedal.number() == 4);
  assert(pedal.step(1, true, 1001 + stage::kLoadingMs) && pedal.number() == 5);
}

void sets() {
  Stage pedal = withSet(5, 2);

  // The set it has, sent again: the place stays, if there still is one.
  assert(sendSet(pedal, 1, 5) == stage::SetTaken && pedal.place() == 2);
  assert(sendSet(pedal, 1, 3) == stage::SetTaken && pedal.place() == 2);
  assert(sendSet(pedal, 1, 2) == stage::SetTaken && pedal.place() == stage::kNone);

  // Another one: no song is on.
  pedal = withSet(5, 2);
  assert(sendSet(pedal, 2, 99) == stage::SetTaken);
  assert(state(pedal, stage::SetTaken) == message({0x41, 2, 0, 2, 99, 0x7F, 2, 0x7F, 0x7F}));
  send(pedal, message({0x05, 98, 1}));
  assert(pedal.number() == 99 && pedal.set().songs[98].program == 108);

  // The high byte of the id counts too, and an empty set is one.
  assert(send(pedal, message({0x01, 1, 2, 0})) == stage::Nothing);
  assert(send(pedal, message({0x03, 0})) == stage::SetTaken);
  assert(state(pedal, stage::SetTaken) == message({0x41, 2, 1, 2, 0, 0x7F, 2, 0x7F, 0x7F}));

  // Numbers stay as on the iPad when a song is left out, and a song that
  // stands there twice is two places. The order of the places doesn't matter.
  assert(send(pedal, message({0x01, 0, 3, 3})) == stage::Nothing);
  send(pedal, message({0x02, 2, 0, 20, 4}));
  send(pedal, message({0x02, 0, 0, 20, 1}));
  send(pedal, message({0x02, 1, 0, 21, 3}));
  assert(send(pedal, message({0x03, 2 ^ 20 ^ 4 ^ 20 ^ 1 ^ 1 ^ 21 ^ 3})) == stage::SetTaken);
  send(pedal, message({0x05, 0, 1}), 0);
  assert(pedal.step(1, true, 20000) && pedal.number() == 3);
  assert(pedal.step(1, true, 40000)->program == 20 && pedal.number() == 4);
}

// Refused, each of these leaves the set and the place as they were.
void refused() {
  Stage pedal = withSet(5, 2);
  const auto refuses = [&](std::initializer_list<Bytes> messages) {
    Why why = stage::Nothing;
    for (const Bytes &m : messages) why = send(pedal, m);
    assert(why == stage::SetRefused);
    assert(state(pedal, why) == message({0x41, 2, 0, 1, 5, 2, 3, 0x7F, 0x7F}));
    assert(pedal.set().songs[4].program == 14);
  };
  const Bytes begin = message({0x01, 0, 9, 2});
  const Bytes first = message({0x02, 0, 0, 7, 1}), second = message({0x02, 1, 0, 8, 2});
  const uint8_t check = 7 ^ 1 ^ 1 ^ 8 ^ 2;

  refuses({message({0x03, 0})});                                // nothing began
  refuses({begin, first, message({0x03, 7 ^ 1})});              // one missing
  refuses({begin, first, first, message({0x03, 0})});           // one twice, one missing
  refuses({begin, first, second, message({0x03, check ^ 1})});  // the check
  refuses({begin, first, second, message({0x03})});             // no check
  refuses({begin, first, second, begin, second, message({0x03, 1 ^ 8 ^ 2})});  // began again
  refuses({message({0x01, 0, 9, 100}), message({0x03, 0})});    // too many
  refuses({begin, first, message({0x02, 1, 16, 8, 2}), message({0x03, check ^ 16})});
  refuses({begin, first, message({0x02, 1, 0, 8, 0}), message({0x03, check ^ 2})});
  refuses({begin, first, message({0x02, 1, 0, 8, 100}), message({0x03, check ^ 2 ^ 100})});
  refuses({begin, first, message({0x02, 1, 0, 8}), message({0x03, check ^ 2})});
  refuses({begin, first, message({0x02, 2, 0, 8, 2}), message({0x03, check ^ 1 ^ 2})});

  // And the same messages, whole.
  for (const Bytes &m : {begin, first, second}) send(pedal, m);
  assert(send(pedal, message({0x03, check})) == stage::SetTaken);
  assert(send(pedal, message({0x03, check})) == stage::SetRefused);
}

// What NVS kept comes back as it was, and sends or starts nothing.
void restored() {
  const Stage before = withSet(5, 3);
  assert(before.set().size() == 18);
  Stage pedal;
  pedal.restore(before.set(), before.set().size(), before.place());
  assert(pedal.number() == 4 && pedal.place() == 3);
  assert(pedal.step(1, true, 0) && pedal.number() == 5);

  Stage none;
  none.restore(before.set(), before.set().size(), stage::kNone);
  assert(none.number() == 0 && none.set().count == 5);

  // Nothing kept, or something else: as if new.
  for (size_t size : {size_t(0), size_t(2), size_t(17), size_t(19)}) {
    Stage empty;
    empty.restore(before.set(), size, 3);
    assert(empty.number() == 0 && empty.set().count == 0);
  }
  stage::Set wrong = before.set();
  wrong.count = 120;
  Stage empty;
  empty.restore(wrong, wrong.size(), 3);
  assert(empty.number() == 0 && empty.set().count == 0);
}

void reader() {
  Stage pedal = withSet(5, 2);
  const Bytes ask = message({0x04});

  // Other MIDI before, a clock inside, and one that was cut off.
  assert(send(pedal, {0xB0, 85, 127, 0xF7}) == stage::Nothing);
  assert(send(pedal, {0xF0, 0x7D, 0xF8, 0x54, 0x46, 0x04, 0xF7}) == stage::Asked);
  assert(send(pedal, {0xF0, 0x7D, 0x54}) == stage::Nothing);
  assert(send(pedal, ask) == stage::Asked && send(pedal, ask) == stage::Asked);
  assert(send(pedal, {0xF0, 0x7D, 0x54, 0xB0, 85, 127, 0xF7}) == stage::Nothing);

  // Someone else's, short and long.
  assert(send(pedal, {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7}) == stage::Nothing);
  assert(send(pedal, {0xF0, 0x7D, 0x54, 0x46, 0xF7}) == stage::Nothing);
  assert(send(pedal, message({0x7E})) == stage::Nothing);
  Bytes big = {0xF0, 0x7D, 0x54, 0x46, 0x04};
  big.resize(500, 0x04);
  big.push_back(0xF7);
  assert(send(pedal, big) == stage::Nothing);
  assert(send(pedal, ask) == stage::Asked);

  // Every message fits one Bluetooth packet at the smallest size there is: 20
  // bytes, of which a header and two timestamps are three. The state is the
  // longest.
  assert(sizeof(stage::State) + 3 <= 20);
  assert(message({0x02, 0, 0, 0, 1}).size() < sizeof(stage::State));
}

int main() {
  fresh();
  walk();
  whileLoading();
  notConnected();
  toldByTheHost();
  ago();
  placed();
  sets();
  refused();
  restored();
  reader();
}
