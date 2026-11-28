// SPDX-License-Identifier: GPL-2.0-or-later

#include "z2s/state_cache.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

#include "z2s/log.h"

namespace z2s {

using json = nlohmann::json;

namespace {

// Field names in the file. The list follows ChannelState.
const std::pair<const char *, double ChannelState::*> kFields[] = {
    {"primary", &ChannelState::primary},
    {"secondary", &ChannelState::secondary},
    {"power", &ChannelState::power},
    {"voltage", &ChannelState::voltage},
    {"current", &ChannelState::current},
    {"mode", &ChannelState::mode},
    {"heating", &ChannelState::heating},
    {"valve", &ChannelState::valve},
    {"program", &ChannelState::program},
    {"brightness", &ChannelState::brightness},
    {"color_brightness", &ChannelState::colorBrightness},
    {"white_temperature", &ChannelState::whiteTemperature},
    {"color", &ChannelState::color},
};

}  // namespace

StateCache::StateCache(std::string path, std::function<int64_t()> clockS,
                       int64_t maxAgeS)
    : path_(std::move(path)), clockS_(std::move(clockS)), maxAgeS_(maxAgeS) {}

void StateCache::load() {
  devices_.clear();
  dirty_ = false;
  std::ifstream in(path_);
  if (!in.is_open()) return;
  json root = json::parse(in, nullptr, false);
  if (root.is_discarded() || !root.is_object() ||
      !root.value("devices", json()).is_object()) {
    Z2S_LOG_WARNING("Channel state file %s is invalid, ignoring it",
                    path_.c_str());
    return;
  }
  size_t count = 0;
  for (auto &[id, channels] : root["devices"].items()) {
    if (!channels.is_object()) continue;
    for (auto &[key, saved] : channels.items()) {
      if (!saved.is_object() || !saved.value("time", json()).is_number()) {
        continue;
      }
      Entry entry;
      entry.timeS = saved["time"].get<int64_t>();
      for (const auto &[name, field] : kFields) {
        auto it = saved.find(name);
        if (it != saved.end() && it->is_number()) {
          entry.state.*field = it->get<double>();
        }
      }
      if (isEmpty(entry.state)) continue;
      devices_[id][key] = entry;
      count++;
    }
  }
  Z2S_LOG_INFO("Last channel states loaded: %zu channel(s)", count);
}

bool StateCache::save() {
  if (!dirty_) return true;
  json devices = json::object();
  for (const auto &[id, channels] : devices_) {
    json saved = json::object();
    for (const auto &[key, entry] : channels) {
      json fields = {{"time", entry.timeS}};
      for (const auto &[name, field] : kFields) {
        double value = entry.state.*field;
        if (std::isfinite(value)) fields[name] = value;
      }
      saved[key] = fields;
    }
    devices[id] = saved;
  }
  json root = {{"version", 1}, {"devices", devices}};

  std::string tmpPath = path_ + ".tmp";
  {
    std::ofstream out(tmpPath, std::ios::trunc);
    out << root.dump() << "\n";
    if (!out.good()) {
      Z2S_LOG_WARNING("Cannot write channel state file %s", tmpPath.c_str());
      return false;
    }
  }
  if (std::rename(tmpPath.c_str(), path_.c_str()) != 0) {
    Z2S_LOG_WARNING("Cannot rename %s to %s", tmpPath.c_str(), path_.c_str());
    return false;
  }
  dirty_ = false;
  return true;
}

void StateCache::update(const std::string &deviceId,
                        const std::string &channelKey,
                        const ChannelState &state) {
  if (isEmpty(state)) return;
  Entry &entry = devices_[deviceId][channelKey];
  entry.state = mergeState(entry.state, state);
  entry.timeS = clockS_();
  dirty_ = true;
}

std::optional<ChannelState> StateCache::find(
    const std::string &deviceId, const std::string &channelKey) const {
  auto device = devices_.find(deviceId);
  if (device == devices_.end()) return std::nullopt;
  auto channel = device->second.find(channelKey);
  if (channel == device->second.end()) return std::nullopt;
  int64_t age = clockS_() - channel->second.timeS;
  if (age > maxAgeS_) return std::nullopt;
  return channel->second.state;
}

}  // namespace z2s
