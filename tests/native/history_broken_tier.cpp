#define main existing_retention_test_main
#include "history_retention.cpp"
#undef main

int main() {
  // One unreadable archive must not stop the recording of all others.
  LittleFS.files.clear();
  HistoryStore first;
  assert(first.begin() && first.migrateCompact());
  assert(first.error().length() == 0);
  auto damaged = std::make_shared<TestFileData>();
  damaged->bytes = {1, 2, 3};
  LittleFS.files["/day.bin"] = damaged;

  HistoryStore history;
  assert(history.begin() && history.ready());
  assert(history.error() == String("tier:day.bin"));
  const uint32_t at = start + 7 * 86400;
  assert(history.importRecord(Tier::Minute, {at, 5, 5, 5, 100, 1}));
  history.update(at + 60, 10, 101, 1);
  history.update(at + 120, 20, 102, 1);
  assert(history.flushPending(Tier::Minute));
  assert(history.flushPending(Tier::Day));
  assert(read(history, Tier::Minute).size() >= 3);
  assert(read(history, Tier::Day).empty());
  assert(!history.importRecord(Tier::Day, {at, 5, 5, 5, 100, 1}));
  assert(!history.migrateCompact());
  // The damaged file is evidence and stays byte for byte.
  assert(LittleFS.files["/day.bin"]->bytes == std::vector<uint8_t>({1, 2, 3}));

  // Setting it aside keeps the bytes and resumes recording in a new file.
  assert(history.quarantineBroken());
  assert(history.error() == String("replaced:day.bin"));
  assert(LittleFS.files["/day.bin.bad"]->bytes == std::vector<uint8_t>({1, 2, 3}));
  assert(history.importRecord(Tier::Day, {at, 5, 5, 5, 100, 1}));
  // A second failure never overwrites the first evidence.
  LittleFS.files["/day.bin"]->bytes = {9};
  HistoryStore again;
  assert(again.begin() && !again.quarantineBroken());
  assert(again.error() == String("tier:day.bin"));
  assert(LittleFS.files["/day.bin.bad"]->bytes.size() == 3);

  // Only the user's explicit clear resets it.
  assert(again.clear(Tier::Day));
  assert(again.error().length() == 0);

  // A new file created in place of a compact one must survive the next boot.
  for (const bool viaClear : {false, true}) {
    for (const Tier tier : {Tier::Minute, Tier::QuarterHour, Tier::Hour, Tier::Day,
                            Tier::HalfHour, Tier::FiveMinute}) {
      LittleFS.files.clear();
      HistoryStore compact;
      assert(compact.begin() && compact.migrateCompact());
      if (viaClear) {
        assert(compact.clear(tier));
      } else {
        const char *paths[] = {"/minute.bin", "/quarter.bin", "/hour.bin",
                               "/day.bin", "/half.bin", "/five.bin"};
        // Compact magic followed by garbage.
        LittleFS.files[paths[int(tier)]]->bytes.resize(7);
        assert(compact.begin() && compact.quarantineBroken());
      }
      assert(compact.importRecord(tier, {at, 5, 5, 5, 100, 1}));
      HistoryStore next;
      assert(next.begin());
      assert(next.error().length() == 0);
      assert(read(next, tier).size() == 1);
    }
  }

  // Nothing readable at all still counts as not ready.
  for (const char *path : {"/minute.bin", "/quarter.bin", "/hour.bin",
                           "/day.bin", "/half.bin", "/five.bin"}) {
    auto file = std::make_shared<TestFileData>();
    file->bytes = {1, 2, 3};
    LittleFS.files[path] = file;
  }
  HistoryStore dead;
  assert(!dead.begin() && !dead.ready());
  puts("PASS: a damaged history tier is isolated and preserved");
}
