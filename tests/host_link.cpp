#include "host_link.h"
#include <cassert>

int main() {
  HostLink link;
  assert(!link.listens());

  link.encrypted(true);
  assert(!link.listens());
  link.subscribed(true);
  assert(link.listens());
  link.subscribed(false);
  assert(!link.listens());
  link.subscribed(true);
  assert(link.listens());

  // The next link starts from nothing, here with the subscription first.
  link.disconnected();
  assert(!link.listens());
  link.subscribed(true);
  assert(!link.listens());
  link.encrypted(true);
  assert(link.listens());

  link.disconnected();
  link.encrypted(true);
  assert(!link.listens());

  // The encryption failed.
  link.subscribed(true);
  link.encrypted(false);
  assert(!link.listens());
}
