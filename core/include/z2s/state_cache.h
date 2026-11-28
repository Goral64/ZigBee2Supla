// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include "z2s/channel.h"

namespace z2s {

// Last known state of every channel, kept in a JSON file. zigbee2mqtt does
// not retain device states by default, so after a restart of the gateway
// a sensor would stay offline in Supla until it reports again (a contact
// sensor only when it is opened or closed). States restored from the file
// are used until the device reports.
class StateCache {
 public:
  // Contact sensors report only on change, so a state is restored even when
  // it is many hours old.
  static constexpr int64_t kDefaultMaxAgeS = 24 * 3600;

  // `clockS` returns the wall clock time in seconds (it must survive a
  // restart, unlike the monotonic time of the event loop).
  StateCache(std::string path, std::function<int64_t()> clockS,
             int64_t maxAgeS = kDefaultMaxAgeS);

  // Loads the file. A missing or broken file gives an empty cache (the
  // states are only a hint, nothing is lost).
  void load();
  // Writes the file (temporary file + rename) when anything changed since
  // the last save.
  bool save();
  bool dirty() const { return dirty_; }

  // Merges a reported state into the cached one.
  void update(const std::string &deviceId, const std::string &channelKey,
              const ChannelState &state);
  // The cached state, when it is not older than the limit.
  std::optional<ChannelState> find(const std::string &deviceId,
                                   const std::string &channelKey) const;

 private:
  struct Entry {
    ChannelState state;
    int64_t timeS = 0;
  };

  std::string path_;
  std::function<int64_t()> clockS_;
  int64_t maxAgeS_;
  std::map<std::string, std::map<std::string, Entry>> devices_;
  bool dirty_ = false;
};

}  // namespace z2s
