// SPDX-License-Identifier: GPL-2.0-or-later

#include "z2s/state_cache.h"

#include <gtest/gtest.h>
#include <unistd.h>

#include <cmath>
#include <fstream>
#include <memory>
#include <string>

using namespace z2s;

namespace {

class StateCacheTest : public ::testing::Test {
 protected:
  void SetUp() override {
    char tmpl[] = "/tmp/z2s_states_XXXXXX";
    dir_ = mkdtemp(tmpl);
    path_ = dir_ + "/states.json";
  }
  void TearDown() override {
    unlink(path_.c_str());
    unlink((path_ + ".tmp").c_str());
    rmdir(dir_.c_str());
  }
  std::unique_ptr<StateCache> makeCache() {
    return std::make_unique<StateCache>(path_, [this] { return now_; }, 3600);
  }

  std::string dir_;
  std::string path_;
  int64_t now_ = 1'800'000'000;
};

}  // namespace

TEST_F(StateCacheTest, KeepsStatesAcrossRestarts) {
  {
    auto cache = makeCache();
    cache->load();
    EXPECT_FALSE(cache->find("0x01", "temperature+humidity").has_value());
    ChannelState state;
    state.primary = 21.5;
    cache->update("0x01", "temperature+humidity", state);
    // A partial report keeps the other fields.
    ChannelState humidity;
    humidity.secondary = 40;
    cache->update("0x01", "temperature+humidity", humidity);
    ChannelState meter;
    meter.primary = 12.34567;
    meter.power = 0;
    cache->update("0x02", "energy", meter);
    EXPECT_TRUE(cache->dirty());
    ASSERT_TRUE(cache->save());
    EXPECT_FALSE(cache->dirty());
  }
  auto cache = makeCache();
  cache->load();
  auto th = cache->find("0x01", "temperature+humidity");
  ASSERT_TRUE(th.has_value());
  EXPECT_DOUBLE_EQ(th->primary, 21.5);
  EXPECT_DOUBLE_EQ(th->secondary, 40);
  EXPECT_TRUE(std::isnan(th->power));
  auto em = cache->find("0x02", "energy");
  ASSERT_TRUE(em.has_value());
  EXPECT_DOUBLE_EQ(em->primary, 12.34567);
  EXPECT_DOUBLE_EQ(em->power, 0);
  EXPECT_FALSE(cache->find("0x02", "state").has_value());
}

TEST_F(StateCacheTest, OldStatesAreNotRestored) {
  auto cache = makeCache();
  ChannelState state;
  state.primary = 1;
  cache->update("0x01", "contact", state);
  now_ += 3600;
  EXPECT_TRUE(cache->find("0x01", "contact").has_value());
  now_ += 1;
  EXPECT_FALSE(cache->find("0x01", "contact").has_value());
  // A new report makes it fresh again.
  cache->update("0x01", "contact", state);
  EXPECT_TRUE(cache->find("0x01", "contact").has_value());
}

TEST_F(StateCacheTest, BrokenFileGivesEmptyCache) {
  {
    std::ofstream out(path_);
    out << "{\"devices\": {\"0x01\": {\"contact\": {\"primary\": 1}}, "
           "\"0x02\": 5}";
  }
  auto cache = makeCache();
  cache->load();
  EXPECT_FALSE(cache->find("0x01", "contact").has_value());

  {
    std::ofstream out(path_);
    out << "{\"devices\": {\"0x01\": {\"contact\": {\"primary\": 1}, "
           "\"state\": {\"time\": 1800000000, \"primary\": 0}}, "
           "\"0x02\": 5}}";
  }
  cache->load();
  // An entry without its time is skipped, the rest is used.
  EXPECT_FALSE(cache->find("0x01", "contact").has_value());
  auto state = cache->find("0x01", "state");
  ASSERT_TRUE(state.has_value());
  EXPECT_DOUBLE_EQ(state->primary, 0);
}

TEST_F(StateCacheTest, NothingIsWrittenWithoutChanges) {
  auto cache = makeCache();
  cache->load();
  ASSERT_TRUE(cache->save());
  EXPECT_NE(access(path_.c_str(), F_OK), 0);
  cache->update("0x01", "contact", ChannelState{});
  EXPECT_FALSE(cache->dirty());
}
