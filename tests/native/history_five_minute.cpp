#define main existing_retention_test_main
#include "history_retention.cpp"
#undef main

int main() {
  LittleFS.files.clear();
  HistoryStore history;
  assert(history.begin() && history.migrateCompact());
  const uint32_t first = (start / 300 + 1) * 300;
  for (unsigned i = 0; i < 10; ++i)
    assert(history.importRecord(Tier::Minute,
        {first + i * 60, float(i * 10), float(i), float(100 + i),
         1000.125f + i, 7.125f + i}));
  history.update(first + HistoryRetention::kMinuteSeconds + 299, 10, 2000, 20);
  assert(read(history, Tier::FiveMinute).empty());
  std::map<std::string, std::vector<uint8_t>> beforePromotion;
  for (const auto &entry : LittleFS.files) beforePromotion[entry.first] = entry.second->bytes;
  fsMutationCount = 0;
  history.update(first + HistoryRetention::kMinuteSeconds + 300, 10, 2000, 20);
  const int operations = fsMutationCount;
  auto values = read(history, Tier::FiveMinute);
  assert(values.size() == 1 && values[0].timestamp == first);
  assert(values[0].averageW == 20 && values[0].minimumW == 0 && values[0].maximumW == 104);
  assert(values[0].importKwh == 1004.125f && values[0].exportKwh == 11.125f);
  HistoryStore reboot;
  assert(reboot.begin());
  reboot.update(first + HistoryRetention::kMinuteSeconds + 600, 10, 2000, 20);
  values = read(reboot, Tier::FiveMinute);
  assert(values.size() == 2 && values[1].averageW == 70);
  assert(values[1].importKwh == 1009.125f && values[1].exportKwh == 16.125f);
  reboot.update(first + HistoryRetention::kMinuteSeconds + 600, 10, 2000, 20);
  assert(read(reboot, Tier::FiveMinute).size() == 2);
  for (int cut = 0; cut < operations; ++cut) {
    for (size_t prefix : {size_t(0), size_t(17), SIZE_MAX}) {
      LittleFS.files.clear();
      for (const auto &entry : beforePromotion) {
        auto file = std::make_shared<TestFileData>();
        file->bytes = entry.second;
        LittleFS.files[entry.first] = file;
      }
      HistoryStore attempt;
      assert(attempt.begin());
      fsMutationCount = 0; fsMutationCut = cut; fsMutationPrefix = prefix;
      try { attempt.update(first + HistoryRetention::kMinuteSeconds + 300, 10, 2000, 20); }
      catch (const TestPowerCut &) {}
      fsMutationCut = -1;
      HistoryStore recovered;
      assert(recovered.begin());
      recovered.update(first + HistoryRetention::kMinuteSeconds + 600, 10, 2000, 20);
      const auto rows = read(recovered, Tier::FiveMinute);
      assert(rows.size() == 2);
      assert(rows[0].averageW == 20 && rows[1].averageW == 70);
      assert(rows[0].importKwh == 1004.125f && rows[1].importKwh == 1009.125f);
      assert(read(recovered, Tier::Minute).size() >= 10);
    }
  }

  // A migrated legacy minute file may begin at :04 while an older five-minute
  // archive already owns the :00 bucket.  That short overlapping prefix must
  // not freeze all future history writes: the existing :00 value remains
  // authoritative and complete later buckets are still verified before space
  // is reclaimed.
  LittleFS.files.clear();
  HistoryStore overlap;
  assert(overlap.begin() && overlap.migrateCompact());
  const uint32_t overlapStart = first + 2 * 86400;
  assert(overlap.importRecord(Tier::FiveMinute,
      {overlapStart, 9, 9, 9, 900, 9}));
  for (unsigned i = 0; i < 64; ++i)
    assert(overlap.importRecord(Tier::Minute,
        {overlapStart + 240 + i * 60, float(20 + i), float(20 + i),
         float(20 + i), 1000.0f + i, 10.0f + i}));
  const uint32_t resumedAt = overlapStart + HistoryRetention::kMinuteSeconds + 3600;
  overlap.update(resumedAt, 77, 2000, 20);
  overlap.update(resumedAt + 60, 78, 2001, 21);
  const auto overlapMinutes = read(overlap, Tier::Minute);
  assert(!overlapMinutes.empty());
  assert(overlapMinutes.back().timestamp == resumedAt);
  const auto overlapFive = read(overlap, Tier::FiveMinute);
  assert(!overlapFive.empty() && overlapFive.front().timestamp == overlapStart);
  assert(overlapFive.front().averageW == 9);  // Existing parent stays unchanged.

  // Same shape as the affected migrated archive: 25 physical compact blocks
  // because the legacy minute ring contains small gaps, with a first sample
  // at :04 and an older five-minute :00 value.  The full compact block count
  // forces the safe shrink path before a current minute can be committed.
  LittleFS.files.clear();
  HistoryStore migratedTail;
  assert(migratedTail.begin());
  const uint32_t tailStart = overlapStart + 3 * 86400;
  for (unsigned i = 0; i < 35; ++i)
    assert(migratedTail.importRecord(Tier::FiveMinute,
        {tailStart + i * 300, 9, 9, 9, 900.0f + i, 9}));
  uint32_t tailLast = 0;
  for (unsigned i = 0; i < 1456; ++i) {
    const uint32_t timestamp = tailStart + 34 * 300 + 240 + i * 60 +
                               (i / 60) * 300;
    assert(migratedTail.importRecord(Tier::Minute,
        {timestamp, 20, 20, 20, 1000.0f + i, 10}));
    tailLast = timestamp;
  }
  assert(migratedTail.migrateCompact());
  const uint32_t tailNow = tailLast + HistoryRetention::kMinuteSeconds + 3600;
  migratedTail.update(tailNow, 88, 3000, 30);
  migratedTail.update(tailNow + 60, 89, 3001, 31);
  const auto resumedMinutes = read(migratedTail, Tier::Minute);
  assert(!resumedMinutes.empty());
  assert(resumedMinutes.back().timestamp == tailNow);

  // Continuous legacy tail from the field image: 35 old five-minute records
  // ending at :00 followed by 1,456 minute records beginning at :04.
  LittleFS.files.clear();
  HistoryStore continuousTail;
  assert(continuousTail.begin());
  const uint32_t continuousStart = tailStart + 10 * 86400;
  for (unsigned i = 0; i < 35; ++i)
    assert(continuousTail.importRecord(Tier::FiveMinute,
        {continuousStart + i * 300, 9, 9, 9, 900.0f + i, 9}));
  uint32_t continuousLast = 0;
  for (unsigned i = 0; i < 1456; ++i) {
    const uint32_t timestamp = continuousStart + 34 * 300 + 240 + i * 60;
    assert(continuousTail.importRecord(Tier::Minute,
        {timestamp, 20, 20, 20, 1000.0f + i, 10}));
    continuousLast = timestamp;
  }
  assert(continuousTail.migrateCompact());
  const uint32_t continuousNow =
      continuousLast + HistoryRetention::kMinuteSeconds + 3600;
  continuousTail.update(continuousNow, 88, 3000, 30);
  continuousTail.update(continuousNow + 60, 89, 3001, 31);
  const auto continuousMinutes = read(continuousTail, Tier::Minute);
  assert(!continuousMinutes.empty());
  assert(continuousMinutes.back().timestamp == continuousNow);

  // A clearly impossible future tail must not block all following samples.
  // The compact writer may replace only that all-future trailing block; valid
  // older records remain intact and a normal small clock correction is not
  // accepted by this path.
  LittleFS.files.clear();
  HistoryStore futureTail;
  assert(futureTail.begin());
  const uint32_t futureBase = continuousStart + 20 * 86400;
  for (unsigned i = 0; i < 64; ++i)
    assert(futureTail.importRecord(Tier::Minute,
        {futureBase + i * 60, 20, 20, 20, 1000.0f + i, 10}));
  const uint32_t repairedNow = futureBase + 2 * 86400;
  const uint32_t impossibleFuture = repairedNow + 8 * 86400;
  assert(futureTail.importRecord(Tier::Minute,
      {impossibleFuture, 30, 30, 30, 2000, 20}));
  assert(futureTail.migrateCompact());
  futureTail.update(repairedNow, 77, 3000, 30);
  futureTail.update(repairedNow + 60, 78, 3001, 31);
  const auto repairedMinutes = read(futureTail, Tier::Minute);
  assert(!repairedMinutes.empty());
  assert(repairedMinutes.back().timestamp == repairedNow);
  assert(repairedMinutes.back().timestamp < impossibleFuture);

  // A future tail can also make the oldest compact minute block exceed its
  // normal physical block budget.  Retention must permit the repair write
  // before attempting any further shrink, otherwise the pending aggregate
  // would remain blocked forever.
  LittleFS.files.clear();
  HistoryStore blockedFutureTail;
  assert(blockedFutureTail.begin());
  const uint32_t blockedBase = futureBase + 30 * 86400;
  for (unsigned i = 0; i < 35; ++i)
    assert(blockedFutureTail.importRecord(Tier::FiveMinute,
        {blockedBase + i * 300, 9, 9, 9, 900.0f + i, 9}));
  uint32_t blockedLast = 0;
  for (unsigned i = 0; i < 1456; ++i) {
    const uint32_t timestamp = blockedBase + 34 * 300 + 240 + i * 60 +
                               (i / 60) * 300;
    assert(blockedFutureTail.importRecord(Tier::Minute,
        {timestamp, 20, 20, 20, 1000.0f + i, 10}));
    blockedLast = timestamp;
  }
  const uint32_t blockedNow = blockedLast + 2 * 86400;
  assert(blockedFutureTail.importRecord(Tier::Minute,
      {blockedNow + 8 * 86400, 30, 30, 30, 3000, 30}));
  assert(blockedFutureTail.migrateCompact());
  blockedFutureTail.update(blockedNow, 77, 4000, 40);
  blockedFutureTail.update(blockedNow + 60, 78, 4001, 41);
  const auto blockedRepaired = read(blockedFutureTail, Tier::Minute);
  assert(!blockedRepaired.empty());
  assert(blockedRepaired.back().timestamp == blockedNow);

  // Fill every new-format ring, including wrap and its extra working block.
  LittleFS.files.clear();
  LittleFS.enforceCapacity = true;
  HistoryStore full;
  assert(full.begin() && full.migrateCompact());
  const Tier tiers[] = {Tier::Minute, Tier::FiveMinute, Tier::QuarterHour,
                        Tier::HalfHour, Tier::Hour, Tier::Day};
  const unsigned counts[] = {1440, 288, 460 * 96, 365 * 48, 365 * 24, 3650};
  const unsigned steps[] = {60, 300, 900, 1800, 3600, 86400};
  for (unsigned t = 0; t < 6; ++t) {
    for (unsigned i = 0; i < counts[t] + 128; ++i)
      assert(full.importRecord(tiers[t],
          {start + i * steps[t], 12.3f, -1.2f, 40.1f, float(i) + .125f, 5.125f}));
    const auto records = read(full, tiers[t]);
    assert(records.size() >= counts[t]);
    assert(records.back().timestamp == start + (counts[t] + 127) * steps[t]);
  }
  assert(full.totalBytes() - full.usedBytes() >= 48 * 1024);
  HistoryStore again;
  assert(again.begin() && again.compactActive());
  for (unsigned t = 0; t < 6; ++t) assert(read(again, tiers[t]).size() >= counts[t]);
  const size_t filledBytes = full.usedBytes();
  for (unsigned t = 0; t < 6; ++t)
    for (unsigned i = counts[t] + 128; i < counts[t] + 256; ++i)
      assert(again.importRecord(tiers[t],
          {start + i * steps[t], 12.3f, -1.2f, 40.1f, float(i) + .125f, 5.125f}));
  assert(again.usedBytes() == filledBytes); // A reboot must not enlarge any ring.
  printf("PASS: 1->5 minute boundary, counters, restart, full six-tier rings; bytes=%zu reserve=%zu\n",
         full.usedBytes(), full.totalBytes() - full.usedBytes());
}
