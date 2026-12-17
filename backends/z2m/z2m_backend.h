// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "z2m_mapper.h"
#include "z2s/backend.h"

struct mosquitto;
struct mosquitto_message;

namespace z2s::z2m {

struct MqttConfig {
  std::string host = "localhost";
  int port = 1883;
  std::string username;
  std::string password;
  std::string clientId = "zigbee2supla";
  std::string baseTopic = "zigbee2mqtt";
  // Thermostats taking the room temperature from another sensor:
  // (thermostat, sensor), each a friendly name or an IEEE address.
  std::vector<std::pair<std::string, std::string>> thermostatSensors;
};

// Backend using an existing zigbee2mqtt installation through MQTT.
class Z2mBackend : public Backend {
 public:
  explicit Z2mBackend(const MqttConfig &config);
  ~Z2mBackend() override;

  void setListener(BackendListener *listener) override { listener_ = listener; }
  bool start() override;
  void stop() override;
  void poll() override;
  bool sendCommand(const std::string &deviceId, const std::string &channelKey,
                   const ChannelCommand &command) override;
  void requestState(const std::string &deviceId) override;
  size_t deviceCount() const override { return deviceCount_; }

  // Processes one MQTT message (public for tests).
  // `retained`: the broker replayed a stored message (button actions in it
  // are old and are ignored).
  void handleMessage(const std::string &topic, const std::string &payload,
                     bool retained = false);
  void handleConnection(bool connected);

 protected:
  // Virtual so that tests can capture outgoing messages.
  virtual void publish(const std::string &topic, const std::string &payload);

 private:
  struct Event {
    enum class Type { Connected, Disconnected, Message } type;
    std::string topic;
    std::string payload;
    bool retained = false;
  };

  static void onConnect(mosquitto *mosq, void *obj, int rc);
  static void onDisconnect(mosquitto *mosq, void *obj, int rc);
  static void onMessage(mosquitto *mosq, void *obj,
                        const mosquitto_message *msg);
  void pushEvent(Event event);
  void handleDeviceList(const std::string &payload);
  // `live`: a new message, not a replay; only then button actions count.
  void handleDeviceState(const std::string &friendlyName,
                         const std::string &payload, bool live);
  void notifyBackendAvailability();
  // IEEE address of a device given by friendly name or IEEE, or "".
  std::string findDevice(const std::string &nameOrIeee) const;
  void resolveThermostatSensors();
  void passTemperature(const std::string &sensorId,
                       const nlohmann::json &state);

  MqttConfig config_;
  BackendListener *listener_ = nullptr;
  size_t deviceCount_ = 0;
  mosquitto *mosq_ = nullptr;

  std::mutex queueMutex_;
  std::deque<Event> queue_;

  bool mqttConnected_ = false;
  bool bridgeOnline_ = true;
  std::map<std::string, Device> devices_;                // by IEEE address
  std::map<std::string, std::string> friendlyNameToId_;  // name -> IEEE
  std::map<std::string, std::string> lastState_;         // name -> payload
  std::map<std::string, bool> lastAvailability_;         // name -> online
  // Sensor IEEE -> IEEE of the thermostats taking its temperature.
  std::map<std::string, std::vector<std::string>> sensorThermostats_;
  struct SentTemperature {
    std::string payload;
    std::chrono::steady_clock::time_point at;
  };
  // Thermostat IEEE -> the last temperature sent to it.
  std::map<std::string, SentTemperature> sentTemperatures_;
};

}  // namespace z2s::z2m
