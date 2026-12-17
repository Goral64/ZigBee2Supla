// SPDX-License-Identifier: GPL-2.0-or-later

#include "z2m_mapper.h"

#include <gtest/gtest.h>
#include <proto.h>

#include "test_util.h"

using namespace z2s;
using namespace z2s::z2m;
using json = nlohmann::json;

namespace {

const Device *findDevice(const std::vector<Device> &devices,
                         const std::string &name) {
  for (const auto &d : devices) {
    if (d.friendlyName == name) return &d;
  }
  return nullptr;
}

}  // namespace

TEST(Z2mMapperTest, SkipsCoordinatorDisabledUnsupportedAndNotInterviewed) {
  auto devices = parseBridgeDevices(loadTestJson("bridge_devices.json"));
  EXPECT_EQ(devices.size(), 5u);
  EXPECT_EQ(findDevice(devices, "Coordinator"), nullptr);
  EXPECT_EQ(findDevice(devices, "W trakcie parowania"), nullptr);
  EXPECT_EQ(findDevice(devices, "Nieobslugiwane"), nullptr);
  EXPECT_EQ(findDevice(devices, "Wylaczone"), nullptr);
}

TEST(Z2mMapperTest, TemperatureHumidityPressureSensor) {
  auto devices = parseBridgeDevices(loadTestJson("bridge_devices.json"));
  auto *d = findDevice(devices, "Salon/czujnik");
  ASSERT_NE(d, nullptr);
  EXPECT_EQ(d->descriptor.id, "0x00158d0001a2b3c4");
  EXPECT_EQ(d->descriptor.manufacturer, "Aqara");
  EXPECT_EQ(d->descriptor.model, "WSDCGQ11LM");
  ASSERT_EQ(d->descriptor.channels.size(), 2u);
  EXPECT_EQ(d->descriptor.channels[0].kind, ChannelKind::Pressure);
  EXPECT_EQ(d->descriptor.channels[1].kind, ChannelKind::TempHumidity);
  EXPECT_EQ(d->descriptor.channels[1].key, "temperature+humidity");

  auto states = extractStates(
      *d, json::parse(R"({"temperature":21.4,"humidity":48.2,"pressure":1003,
                          "battery":97,"linkquality":120})"));
  ASSERT_EQ(states.size(), 2u);
  EXPECT_EQ(states[0].first, "pressure");
  EXPECT_DOUBLE_EQ(states[0].second.primary, 1003);
  EXPECT_EQ(states[1].first, "temperature+humidity");
  EXPECT_DOUBLE_EQ(states[1].second.primary, 21.4);
  EXPECT_DOUBLE_EQ(states[1].second.secondary, 48.2);

  // Partial update: only humidity.
  states = extractStates(*d, json::parse(R"({"humidity":50})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_TRUE(std::isnan(states[0].second.primary));
  EXPECT_DOUBLE_EQ(states[0].second.secondary, 50);
}

TEST(Z2mMapperTest, ContactSensorIsInvertedForSupla) {
  auto devices = parseBridgeDevices(loadTestJson("bridge_devices.json"));
  auto *d = findDevice(devices, "Drzwi wejsciowe");
  ASSERT_NE(d, nullptr);
  ASSERT_EQ(d->descriptor.channels.size(), 1u);
  EXPECT_EQ(d->descriptor.channels[0].kind, ChannelKind::BinarySensor);
  EXPECT_EQ(d->descriptor.channels[0].defaultFunction,
            SUPLA_CHANNELFNC_OPENINGSENSOR_DOOR);

  // contact=true -> door closed -> Supla value 1
  auto states = extractStates(*d, json::parse(R"({"contact":true})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 1);
  states = extractStates(*d, json::parse(R"({"contact":false})"));
  EXPECT_DOUBLE_EQ(states[0].second.primary, 0);
}

TEST(Z2mMapperTest, MultiGangSwitch) {
  auto devices = parseBridgeDevices(loadTestJson("bridge_devices.json"));
  auto *d = findDevice(devices, "Wlacznik kuchnia");
  ASSERT_NE(d, nullptr);
  ASSERT_EQ(d->descriptor.channels.size(), 2u);
  EXPECT_EQ(d->descriptor.channels[0].kind, ChannelKind::Relay);
  EXPECT_EQ(d->descriptor.channels[0].key, "state_l1");
  EXPECT_EQ(d->descriptor.channels[1].key, "state_l2");
  EXPECT_EQ(d->descriptor.channels[0].defaultFunction,
            SUPLA_CHANNELFNC_POWERSWITCH);

  auto states =
      extractStates(*d, json::parse(R"({"state_l1":"ON","state_l2":"OFF"})"));
  ASSERT_EQ(states.size(), 2u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 1);
  EXPECT_DOUBLE_EQ(states[1].second.primary, 0);

  ChannelCommand on;
  on.type = ChannelCommand::Type::TurnOn;
  auto cmd = buildCommand(*d, "state_l2", on);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0], json::parse(R"({"state_l2":"ON"})"));
  EXPECT_TRUE(buildCommand(*d, "unknown", on).empty());
}

TEST(Z2mMapperTest, LightAndMotionSensor) {
  auto devices = parseBridgeDevices(loadTestJson("bridge_devices.json"));
  auto *light = findDevice(devices, "Lampa sypialnia");
  ASSERT_NE(light, nullptr);
  ASSERT_EQ(light->descriptor.channels.size(), 1u);
  EXPECT_EQ(light->descriptor.channels[0].kind, ChannelKind::Light);
  EXPECT_EQ(light->descriptor.channels[0].defaultFunction,
            SUPLA_CHANNELFNC_DIMMER);

  auto *motion = findDevice(devices, "Ruch korytarz");
  ASSERT_NE(motion, nullptr);
  ASSERT_EQ(motion->descriptor.channels.size(), 2u);
  EXPECT_EQ(motion->descriptor.channels[0].defaultFunction,
            SUPLA_CHANNELFNC_MOTION_SENSOR);
  EXPECT_EQ(motion->descriptor.channels[1].kind, ChannelKind::Thermometer);
  auto states = extractStates(*motion, json::parse(R"({"occupancy":true})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 1);
}

TEST(Z2mMapperTest, Availability) {
  EXPECT_EQ(parseAvailability(R"({"state":"online"})"), true);
  EXPECT_EQ(parseAvailability(R"({"state":"offline"})"), false);
  EXPECT_EQ(parseAvailability("online"), true);
  EXPECT_EQ(parseAvailability("offline"), false);
  EXPECT_FALSE(parseAvailability("garbage").has_value());
}

TEST(Z2mMapperTest, DevicesOfUnsupportedKindAreNotBridged) {
  // A radiator valve: its main function ("climate") is not supported yet, and
  // its settings are exposed as switches.
  json valve = json::parse(R"({
    "ieee_address": "0xa4c1380000000099",
    "friendly_name": "Glowica",
    "type": "EndDevice",
    "interview_completed": true,
    "definition": {
      "vendor": "Tuya", "model": "TS0601_thermostat",
      "exposes": [
        {"type": "switch", "features": [
          {"type": "binary", "name": "state", "property": "window_detection",
           "access": 3, "value_on": "ON", "value_off": "OFF"}]},
        {"type": "climate", "features": [
          {"type": "numeric", "name": "local_temperature",
           "property": "local_temperature", "access": 1}]},
        {"type": "numeric", "name": "linkquality", "property": "linkquality",
         "access": 1}
      ]
    }
  })");
  EXPECT_STREQ(unsupportedDeviceKind(valve), "thermostat");
  EXPECT_TRUE(parseBridgeDevices(json::array({valve})).empty());

  // Without the climate expose the same switch is a relay.
  json plain = valve;
  plain["definition"]["exposes"].erase(1);
  EXPECT_EQ(unsupportedDeviceKind(plain), nullptr);
  auto devices = parseBridgeDevices(json::array({plain}));
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices[0].bindings.size(), 1u);
  EXPECT_EQ(devices[0].bindings[0].spec.kind, ChannelKind::Relay);

  for (const char *type : {"cover", "lock", "fan"}) {
    json other = valve;
    other["definition"]["exposes"][1]["type"] = type;
    EXPECT_NE(unsupportedDeviceKind(other), nullptr) << type;
    EXPECT_TRUE(parseBridgeDevices(json::array({other})).empty()) << type;
  }

  // Supported devices from the sample data are not affected.
  for (const auto &dev : loadTestJson("bridge_devices.json")) {
    EXPECT_EQ(unsupportedDeviceKind(dev), nullptr);
  }
}

namespace {

json deviceWithExposes(const json &exposes) {
  json dev = json::parse(R"({
    "ieee_address": "0xa4c1380000000077",
    "friendly_name": "Timer test",
    "type": "Router",
    "interview_completed": true,
    "definition": {"vendor": "Test", "model": "T1"}
  })");
  dev["definition"]["exposes"] = exposes;
  return dev;
}

json relay(const std::string &property, int access = 7) {
  return json{{"type", "switch"},
              {"features", json::array({{{"type", "binary"},
                                         {"name", "state"},
                                         {"property", property},
                                         {"access", access},
                                         {"value_on", "ON"},
                                         {"value_off", "OFF"}}})}};
}

json number(const std::string &property, const std::string &unit, int access,
            double max) {
  return json{{"type", "numeric"}, {"name", property}, {"property", property},
              {"access", access},  {"unit", unit},     {"value_min", 0},
              {"value_max", max}};
}

ChannelCommand turnOn(uint32_t durationMs) {
  ChannelCommand c;
  c.type = ChannelCommand::Type::TurnOn;
  c.durationMs = durationMs;
  return c;
}

}  // namespace

TEST(Z2mMapperTest, PlugCountdownIsDeviceTimer) {
  auto devices = parseBridgeDevices(json::array({deviceWithExposes(
      json::array({relay("state"), number("countdown", "s", 3, 43200)}))}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 1u);
  EXPECT_EQ(d.descriptor.channels[0].countdownStepMs, 1000u);
  EXPECT_EQ(d.descriptor.channels[0].countdownMaxMs, 43200000u);

  // Countdown is started after turning on.
  auto cmd = buildCommand(d, "state", turnOn(30000));
  ASSERT_EQ(cmd.size(), 2u);
  EXPECT_EQ(cmd[0], json::parse(R"({"state":"ON"})"));
  EXPECT_EQ(cmd[1], json::parse(R"({"countdown":30})"));

  cmd = buildCommand(d, "state", turnOn(0));
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0], json::parse(R"({"state":"ON"})"));

  ChannelCommand off;
  off.type = ChannelCommand::Type::TurnOff;
  cmd = buildCommand(d, "state", off);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0], json::parse(R"({"state":"OFF"})"));
}

TEST(Z2mMapperTest, MultiGangCountdownPerChannel) {
  auto devices = parseBridgeDevices(json::array({deviceWithExposes(
      json::array({relay("state_l1"), relay("state_l2"),
                   number("countdown_l1", "s", 7, 43200),
                   number("countdown_l2", "s", 7, 43200)}))}));
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices[0].bindings.size(), 2u);
  EXPECT_EQ(devices[0].bindings[0].timerProperty, "countdown_l1");
  EXPECT_EQ(devices[0].bindings[1].timerProperty, "countdown_l2");
  auto cmd = buildCommand(devices[0], "state_l2", turnOn(5000));
  ASSERT_EQ(cmd.size(), 2u);
  EXPECT_EQ(cmd[1], json::parse(R"({"countdown_l2":5})"));
}

TEST(Z2mMapperTest, WateringTimerIsSetBeforeTurningOn) {
  auto devices = parseBridgeDevices(json::array({deviceWithExposes(
      json::array({relay("state", 3), number("timer", "min", 3, 599),
                   number("time_left", "min", 1, 0)}))}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  EXPECT_EQ(d.descriptor.channels[0].countdownStepMs, 60000u);
  EXPECT_EQ(d.descriptor.channels[0].countdownMaxMs, 599u * 60000u);

  auto cmd = buildCommand(d, "state", turnOn(120000));
  ASSERT_EQ(cmd.size(), 2u);
  EXPECT_EQ(cmd[0], json::parse(R"({"timer":2})"));
  EXPECT_EQ(cmd[1], json::parse(R"({"state":"ON"})"));
}

TEST(Z2mMapperTest, NoDeviceTimerWithoutMatchingProperties) {
  // "timer" alone (no "time_left") may mean something else; a read-only
  // countdown or one without a time unit cannot be used either.
  for (const json &extra :
       {number("timer", "min", 3, 599), number("countdown", "s", 1, 43200),
        number("countdown", "", 3, 43200)}) {
    auto devices = parseBridgeDevices(
        json::array({deviceWithExposes(json::array({relay("state"), extra}))}));
    ASSERT_EQ(devices.size(), 1u);
    EXPECT_EQ(devices[0].descriptor.channels[0].countdownStepMs, 0u)
        << extra.dump();
    EXPECT_TRUE(devices[0].bindings[0].timerProperty.empty());
  }
}

TEST(Z2mMapperTest, ChannelCaptionsDescribeTheChannel) {
  auto devices = parseBridgeDevices(loadTestJson("bridge_devices.json"));
  auto caption = [&](const std::string &device, size_t channel) {
    const Device *d = findDevice(devices, device);
    EXPECT_NE(d, nullptr) << device;
    if (d == nullptr || channel >= d->descriptor.channels.size())
      return std::string();
    return d->descriptor.channels[channel].caption;
  };
  EXPECT_EQ(caption("Wlacznik kuchnia", 0), "przekaźnik L1");
  EXPECT_EQ(caption("Wlacznik kuchnia", 1), "przekaźnik L2");
  EXPECT_EQ(caption("Lampa sypialnia", 0), "światło");
  EXPECT_EQ(caption("Drzwi wejsciowe", 0), "kontaktron");
  EXPECT_EQ(caption("Salon/czujnik", 0), "ciśnienie");
  EXPECT_EQ(caption("Salon/czujnik", 1), "temperatura i wilgotność");
  EXPECT_EQ(caption("Ruch korytarz", 0), "czujnik ruchu");
}

TEST(Z2mMapperTest, PlugWithEnergyGetsElectricityMeter) {
  // Exposes of a Nous A1Z / Tuya TS011F plug.
  auto devices = parseBridgeDevices(json::array({deviceWithExposes(json::array(
      {relay("state"), number("power", "W", 1, 0), number("current", "A", 1, 0),
       number("voltage", "V", 1, 0), number("energy", "kWh", 1, 0)}))}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 2u);
  EXPECT_EQ(d.descriptor.channels[0].kind, ChannelKind::Relay);
  EXPECT_EQ(d.descriptor.channels[1].kind, ChannelKind::ElectricityMeter);
  EXPECT_EQ(d.descriptor.channels[1].key, "energy");
  EXPECT_EQ(d.descriptor.channels[1].caption, "licznik energii");

  auto states =
      extractStates(d, json::parse(R"({"state":"ON","power":57.3,"current":0.25,
                          "voltage":230,"energy":12.34,"linkquality":80})"));
  ASSERT_EQ(states.size(), 2u);
  EXPECT_EQ(states[1].first, "energy");
  EXPECT_DOUBLE_EQ(states[1].second.primary, 12.34);
  EXPECT_DOUBLE_EQ(states[1].second.power, 57.3);
  EXPECT_DOUBLE_EQ(states[1].second.voltage, 230);
  EXPECT_DOUBLE_EQ(states[1].second.current, 0.25);

  // Partial update.
  states = extractStates(d, json::parse(R"({"power":60})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_TRUE(std::isnan(states[0].second.primary));
  EXPECT_DOUBLE_EQ(states[0].second.power, 60);
}

TEST(Z2mMapperTest, MeasurementsWithoutEnergyAreGeneralPurpose) {
  auto devices = parseBridgeDevices(json::array({deviceWithExposes(
      json::array({relay("state"), number("power", "W", 1, 0),
                   number("voltage", "V", 1, 0)}))}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 3u);
  EXPECT_EQ(d.descriptor.channels[1].kind,
            ChannelKind::GeneralPurposeMeasurement);
  EXPECT_EQ(d.descriptor.channels[1].key, "power");
  EXPECT_EQ(d.descriptor.channels[1].caption, "moc");
  EXPECT_EQ(d.descriptor.channels[2].key, "voltage");
  EXPECT_EQ(d.descriptor.channels[2].caption, "napięcie");

  auto states = extractStates(d, json::parse(R"({"voltage":229.5})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_EQ(states[0].first, "voltage");
  EXPECT_DOUBLE_EQ(states[0].second.primary, 229.5);
}

TEST(Z2mMapperTest, BatteryVoltageIsNotMeasurement) {
  // Battery sensors report their battery voltage in mV.
  json contact =
      json{{"type", "binary"}, {"name", "contact"}, {"property", "contact"},
           {"access", 1},      {"value_on", false}, {"value_off", true}};
  auto devices = parseBridgeDevices(json::array({deviceWithExposes(
      json::array({contact, number("voltage", "mV", 1, 0)}))}));
  ASSERT_EQ(devices.size(), 1u);
  EXPECT_EQ(devices[0].descriptor.channels.size(), 1u);

  // A battery device does not get measurement channels even in volts.
  json battery =
      deviceWithExposes(json::array({contact, number("voltage", "V", 1, 0)}));
  battery["power_source"] = "Battery";
  devices = parseBridgeDevices(json::array({battery}));
  ASSERT_EQ(devices.size(), 1u);
  EXPECT_EQ(devices[0].descriptor.channels.size(), 1u);
}

TEST(Z2mMapperTest, DeviceHealth) {
  auto health = extractHealth(json::parse(
      R"({"contact":true,"battery":99.6,"battery_low":false,
          "linkquality":255})"));
  ASSERT_TRUE(health.has_value());
  EXPECT_EQ(health->batteryLevel, 100);
  EXPECT_EQ(health->batteryLow, 0);
  EXPECT_EQ(health->linkQuality, 100);

  health = extractHealth(json::parse(R"({"battery_low":true})"));
  ASSERT_TRUE(health.has_value());
  EXPECT_EQ(health->batteryLevel, -1);
  EXPECT_EQ(health->batteryLow, 1);
  EXPECT_EQ(health->linkQuality, -1);

  EXPECT_FALSE(extractHealth(json::parse(R"({"state":"ON"})")).has_value());
}

TEST(Z2mMapperTest, TuyaBatteryState) {
  auto health = extractHealth(json::parse(R"({"battery_state":"low"})"));
  ASSERT_TRUE(health.has_value());
  EXPECT_EQ(health->batteryLevel, 10);
  health = extractHealth(json::parse(R"({"battery_state":"medium"})"));
  ASSERT_TRUE(health.has_value());
  EXPECT_EQ(health->batteryLevel, 50);
  health = extractHealth(json::parse(R"({"battery_state":"high"})"));
  ASSERT_TRUE(health.has_value());
  EXPECT_EQ(health->batteryLevel, 100);

  // A real percentage wins; unknown values are ignored.
  health =
      extractHealth(json::parse(R"({"battery":80,"battery_state":"low"})"));
  ASSERT_TRUE(health.has_value());
  EXPECT_EQ(health->batteryLevel, 80);
  EXPECT_FALSE(
      extractHealth(json::parse(R"({"battery_state":"full"})")).has_value());
}

TEST(Z2mMapperTest, PowerSource) {
  json dev = deviceWithExposes(json::array({relay("state")}));
  EXPECT_EQ(parseBridgeDevices(json::array({dev}))[0].descriptor.batteryPowered,
            -1);
  dev["power_source"] = "Mains (single phase)";
  EXPECT_EQ(parseBridgeDevices(json::array({dev}))[0].descriptor.batteryPowered,
            0);
  dev["power_source"] = "Battery";
  EXPECT_EQ(parseBridgeDevices(json::array({dev}))[0].descriptor.batteryPowered,
            1);
}

TEST(Z2mMapperTest, BatteryExposeOverridesMainsPowerSource) {
  // Tuya ZTH05 reports "Mains" but runs on a battery.
  json state = json{{"type", "enum"},
                    {"name", "battery_state"},
                    {"property", "battery_state"},
                    {"access", 1},
                    {"values", {"low", "medium", "high"}}};
  json dev = deviceWithExposes(
      json::array({number("temperature", "°C", 1, 1), state}));
  dev["power_source"] = "Mains (single phase)";
  auto devices = parseBridgeDevices(json::array({dev}));
  ASSERT_EQ(devices.size(), 1u);
  EXPECT_EQ(devices[0].descriptor.batteryPowered, 1);

  // The channel layout still follows power_source: a voltage measurement
  // stays on a "Mains" device with a battery expose.
  dev = deviceWithExposes(json::array(
      {number("battery", "%", 1, 100), number("voltage", "V", 1, 0)}));
  dev["power_source"] = "Mains (single phase)";
  devices = parseBridgeDevices(json::array({dev}));
  ASSERT_EQ(devices.size(), 1u);
  EXPECT_EQ(devices[0].descriptor.batteryPowered, 1);
  EXPECT_EQ(devices[0].descriptor.channels.size(), 1u);
}

TEST(Z2mMapperTest, LightSensorIsGeneralPurposeMeasurement) {
  json sensor = deviceWithExposes(json::array(
      {number("battery", "%", 1, 100), number("illuminance", "lx", 5, 0)}));
  sensor["power_source"] = "Battery";
  auto devices = parseBridgeDevices(json::array({sensor}));
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices[0].descriptor.channels.size(), 1u);
  const ChannelSpec &spec = devices[0].descriptor.channels[0];
  EXPECT_EQ(spec.kind, ChannelKind::GeneralPurposeMeasurement);
  EXPECT_EQ(spec.key, "illuminance");
  EXPECT_EQ(spec.caption, "natężenie światła");
  EXPECT_EQ(spec.unit, "lx");
  EXPECT_EQ(spec.precision, 0);

  auto states =
      extractStates(devices[0], json::parse(R"({"illuminance":312})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 312);
}

TEST(Z2mMapperTest, FlowIsGeneralPurposeMeasurement) {
  json valve = deviceWithExposes(json::array(
      {number("battery", "%", 1, 100), number("flow", "m³/h", 1, 100)}));
  auto devices = parseBridgeDevices(json::array({valve}));
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices[0].descriptor.channels.size(), 1u);
  const ChannelSpec &spec = devices[0].descriptor.channels[0];
  EXPECT_EQ(spec.kind, ChannelKind::GeneralPurposeMeasurement);
  EXPECT_EQ(spec.key, "flow");
  EXPECT_EQ(spec.caption, "przepływ");
  EXPECT_EQ(spec.unit, "m³/h");

  auto states = extractStates(devices[0], json::parse(R"({"flow":0.6})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 0.6);
}

TEST(Z2mMapperTest, ValveAlarmsFromDeviceStatus) {
  json valve = deviceWithExposes(json::array(
      {number("battery", "%", 1, 100), number("flow", "m³/h", 1, 100),
       json{{"type", "enum"},
            {"name", "current_device_status"},
            {"property", "current_device_status"},
            {"access", 5},
            {"values",
             {"normal_state", "water_shortage", "water_leakage",
              "water_shortage & water_leakage"}}}}));
  valve["power_source"] = "Battery";
  auto devices = parseBridgeDevices(json::array({valve}));
  ASSERT_EQ(devices.size(), 1u);
  const auto &channels = devices[0].descriptor.channels;
  ASSERT_EQ(channels.size(), 3u);
  EXPECT_EQ(channels[0].key, "flow");
  EXPECT_EQ(channels[1].kind, ChannelKind::BinarySensor);
  EXPECT_EQ(channels[1].key, "water_leak");
  EXPECT_EQ(channels[1].defaultFunction, SUPLA_CHANNELFNC_FLOOD_SENSOR);
  EXPECT_EQ(channels[1].caption, "wyciek");
  EXPECT_EQ(channels[2].key, "water_shortage");
  EXPECT_EQ(channels[2].defaultFunction, SUPLA_CHANNELFNC_BINARY_SENSOR);
  EXPECT_EQ(channels[2].caption, "brak wody");

  auto states = extractStates(
      devices[0], json::parse(R"({"current_device_status":"water_shortage"})"));
  ASSERT_EQ(states.size(), 2u);
  EXPECT_EQ(states[0].first, "water_leak");
  EXPECT_DOUBLE_EQ(states[0].second.primary, 0);
  EXPECT_EQ(states[1].first, "water_shortage");
  EXPECT_DOUBLE_EQ(states[1].second.primary, 1);

  states = extractStates(
      devices[0],
      json::parse(
          R"({"current_device_status":"water_shortage & water_leakage"})"));
  ASSERT_EQ(states.size(), 2u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 1);
  EXPECT_DOUBLE_EQ(states[1].second.primary, 1);
}

namespace {

json actionExpose(const std::vector<std::string> &values) {
  return json{{"type", "enum"},
              {"name", "action"},
              {"property", "action"},
              {"access", 1},
              {"values", values}};
}

}  // namespace

TEST(Z2mMapperTest, ButtonIsActionTrigger) {
  // Tuya TS0041.
  json button = deviceWithExposes(
      json::array({number("battery", "%", 1, 100),
                   actionExpose({"single", "double", "hold"})}));
  auto devices = parseBridgeDevices(json::array({button}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 1u);
  const ChannelSpec &spec = d.descriptor.channels[0];
  EXPECT_EQ(spec.kind, ChannelKind::ActionTrigger);
  EXPECT_EQ(spec.key, "action");
  EXPECT_EQ(spec.caption, "przycisk");
  EXPECT_EQ(spec.actionCaps,
            uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1 |
                     SUPLA_ACTION_CAP_SHORT_PRESS_x2 | SUPLA_ACTION_CAP_HOLD});

  auto actions = extractActions(d, json::parse(R"({"action":"double"})"));
  ASSERT_EQ(actions.size(), 1u);
  EXPECT_EQ(actions[0].first, "action");
  EXPECT_EQ(actions[0].second, uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x2});
  EXPECT_TRUE(extractActions(d, json::parse(R"({"action":""})")).empty());
  EXPECT_TRUE(extractActions(d, json::parse(R"({"battery":90})")).empty());
  // Not a channel state.
  EXPECT_TRUE(extractStates(d, json::parse(R"({"action":"single"})")).empty());
}

TEST(Z2mMapperTest, RemoteHasChannelPerButton) {
  json remote = deviceWithExposes(json::array(
      {actionExpose({"1_single", "1_double", "2_single", "2_hold", "10_single",
                     "button_3_triple", "brightness_move_up", "2_release"})}));
  auto devices = parseBridgeDevices(json::array({remote}));
  ASSERT_EQ(devices.size(), 1u);
  const auto &channels = devices[0].descriptor.channels;
  ASSERT_EQ(channels.size(), 4u);
  EXPECT_EQ(channels[0].key, "action_1");
  EXPECT_EQ(channels[0].caption, "przycisk 1");
  EXPECT_EQ(channels[0].actionCaps, uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1 |
                                             SUPLA_ACTION_CAP_SHORT_PRESS_x2});
  EXPECT_EQ(channels[1].key, "action_2");
  EXPECT_EQ(channels[1].actionCaps,
            uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1 | SUPLA_ACTION_CAP_HOLD});
  EXPECT_EQ(channels[2].key, "action_3");
  EXPECT_EQ(channels[2].actionCaps, uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x3});
  EXPECT_EQ(channels[3].key, "action_10");

  auto actions =
      extractActions(devices[0], json::parse(R"({"action":"2_hold"})"));
  ASSERT_EQ(actions.size(), 1u);
  EXPECT_EQ(actions[0].first, "action_2");
  EXPECT_EQ(actions[0].second, uint32_t{SUPLA_ACTION_CAP_HOLD});
  EXPECT_TRUE(extractActions(devices[0],
                             json::parse(R"({"action":"brightness_move_up"})"))
                  .empty());
}

TEST(Z2mMapperTest, OnOffRemote) {
  json remote = deviceWithExposes(json::array(
      {actionExpose({"on", "off", "brightness_move_up", "brightness_stop"})}));
  auto devices = parseBridgeDevices(json::array({remote}));
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices[0].descriptor.channels.size(), 1u);
  EXPECT_EQ(devices[0].descriptor.channels[0].actionCaps,
            uint32_t{SUPLA_ACTION_CAP_TURN_ON | SUPLA_ACTION_CAP_TURN_OFF});
}

namespace {

// Exposes of a Tuya TS0601 radiator head (shortened).
json radiatorHead() {
  return deviceWithExposes(json::parse(R"([
    {"type": "switch", "features": [
      {"type": "binary", "name": "state", "property": "window_detection",
       "access": 3, "value_on": "ON", "value_off": "OFF"}]},
    {"type": "binary", "name": "window_open", "property": "window_open",
     "access": 1, "value_on": true, "value_off": false},
    {"type": "numeric", "name": "position", "property": "position",
     "unit": "%", "access": 1},
    {"type": "climate", "features": [
      {"type": "numeric", "name": "current_heating_setpoint",
       "property": "current_heating_setpoint", "unit": "°C", "access": 3,
       "value_min": 5, "value_max": 35, "value_step": 0.5},
      {"type": "numeric", "name": "local_temperature",
       "property": "local_temperature", "unit": "°C", "access": 1},
      {"type": "enum", "name": "system_mode", "property": "system_mode",
       "access": 3, "values": ["heat", "auto", "off"]},
      {"type": "enum", "name": "preset", "property": "preset", "access": 3,
       "values": ["schedule", "manual", "boost", "eco"]},
      {"type": "enum", "name": "running_state", "property": "running_state",
       "access": 1, "values": ["idle", "heat"]}]},
    {"type": "numeric", "name": "battery", "property": "battery",
     "unit": "%", "access": 1}
  ])"));
}

ChannelCommand thermostatCommand(int mode, double setpoint, bool manual) {
  ChannelCommand c;
  c.type = ChannelCommand::Type::SetThermostat;
  c.mode = mode;
  c.setpoint = setpoint;
  c.manual = manual;
  return c;
}

}  // namespace

TEST(Z2mMapperTest, RadiatorHeadIsThermostat) {
  json head = radiatorHead();
  EXPECT_EQ(unsupportedDeviceKind(head), nullptr);
  auto devices = parseBridgeDevices(json::array({head}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  // Only the thermometer and the thermostat: window detection and the
  // window sensor are settings of the head itself.
  ASSERT_EQ(d.descriptor.channels.size(), 2u);
  EXPECT_EQ(d.descriptor.channels[0].kind, ChannelKind::Thermometer);
  EXPECT_EQ(d.descriptor.channels[0].key, "local_temperature");
  const ChannelSpec &t = d.descriptor.channels[1];
  EXPECT_EQ(t.kind, ChannelKind::Thermostat);
  EXPECT_EQ(t.key, "current_heating_setpoint");
  EXPECT_EQ(t.caption, "termostat");
  EXPECT_EQ(t.thermometerKey, "local_temperature");
  EXPECT_DOUBLE_EQ(t.setpointMin, 5);
  EXPECT_DOUBLE_EQ(t.setpointMax, 35);
  EXPECT_DOUBLE_EQ(t.setpointStep, 0.5);

  auto states = extractStates(d, json::parse(R"({"local_temperature":20.5,
                          "current_heating_setpoint":21,"system_mode":"auto",
                          "running_state":"heat","position":35})"));
  ASSERT_EQ(states.size(), 2u);
  EXPECT_EQ(states[0].first, "local_temperature");
  EXPECT_DOUBLE_EQ(states[0].second.primary, 20.5);
  EXPECT_EQ(states[1].first, "current_heating_setpoint");
  EXPECT_DOUBLE_EQ(states[1].second.primary, 21);
  EXPECT_DOUBLE_EQ(states[1].second.mode, 1);  // own schedule = heating
  EXPECT_DOUBLE_EQ(states[1].second.heating, 1);
  EXPECT_DOUBLE_EQ(states[1].second.valve, 35);
  states = extractStates(d, json::parse(R"({"system_mode":"off"})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.mode, 0);

  // The setpoint goes last: leaving the schedule could change it.
  auto cmd = buildCommand(d, "current_heating_setpoint",
                          thermostatCommand(2, 22.5, true));
  ASSERT_EQ(cmd.size(), 3u);
  EXPECT_EQ(cmd[0], json::parse(R"({"system_mode":"heat"})"));
  EXPECT_EQ(cmd[1], json::parse(R"({"preset":"manual"})"));
  EXPECT_EQ(cmd[2], json::parse(R"({"current_heating_setpoint":22.5})"));
  cmd = buildCommand(d, "current_heating_setpoint",
                     thermostatCommand(1, NAN, false));
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0], json::parse(R"({"system_mode":"off"})"));
  // Relay commands do not apply.
  ChannelCommand on;
  on.type = ChannelCommand::Type::TurnOn;
  EXPECT_TRUE(buildCommand(d, "current_heating_setpoint", on).empty());
}

TEST(Z2mMapperTest, WallThermostatHoldPreset) {
  // Moes BHT-002: "hold" keeps the setpoint, "program" is its schedule.
  json wall = radiatorHead();
  auto &climate = wall["definition"]["exposes"][3]["features"];
  climate[2]["values"] = {"off", "heat"};
  climate[3]["values"] = {"hold", "program"};
  auto devices = parseBridgeDevices(json::array({wall}));
  ASSERT_EQ(devices.size(), 1u);
  auto cmd = buildCommand(devices[0], "current_heating_setpoint",
                          thermostatCommand(0, 19, true));
  ASSERT_EQ(cmd.size(), 2u);
  EXPECT_EQ(cmd[0], json::parse(R"({"preset":"hold"})"));
  EXPECT_EQ(cmd[1], json::parse(R"({"current_heating_setpoint":19})"));
}

TEST(Z2mMapperTest, OccupiedHeatingSetpoint) {
  // Aqara SRTS-A01: "auto" is its schedule.
  json head = radiatorHead();
  auto &climate = head["definition"]["exposes"][3]["features"];
  climate[0]["name"] = "occupied_heating_setpoint";
  climate[0]["property"] = "occupied_heating_setpoint";
  climate[2]["values"] = {"off", "heat"};
  climate[3]["values"] = {"manual", "away", "auto"};
  EXPECT_EQ(unsupportedDeviceKind(head), nullptr);
  auto devices = parseBridgeDevices(json::array({head}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 2u);
  EXPECT_EQ(d.descriptor.channels[1].kind, ChannelKind::Thermostat);
  EXPECT_EQ(d.descriptor.channels[1].key, "occupied_heating_setpoint");

  auto states =
      extractStates(d, json::parse(R"({"occupied_heating_setpoint":21})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.primary, 21);
  auto cmd = buildCommand(d, "occupied_heating_setpoint",
                          thermostatCommand(0, 19, true));
  ASSERT_EQ(cmd.size(), 2u);
  EXPECT_EQ(cmd[0], json::parse(R"({"preset":"manual"})"));
  EXPECT_EQ(cmd[1], json::parse(R"({"occupied_heating_setpoint":19})"));
  ChannelCommand program = thermostatCommand(0, NAN, false);
  program.program = true;
  cmd = buildCommand(d, "occupied_heating_setpoint", program);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0], json::parse(R"({"preset":"auto"})"));
}

TEST(Z2mMapperTest, ClimateWithoutHeatingSetpointIsSkipped) {
  json cooler = radiatorHead();
  cooler["definition"]["exposes"][3]["features"][0]["access"] = 1;
  EXPECT_STREQ(unsupportedDeviceKind(cooler), "thermostat");
  EXPECT_TRUE(parseBridgeDevices(json::array({cooler})).empty());
}

TEST(Z2mMapperTest, ThermostatProgram) {
  auto devices = parseBridgeDevices(json::array({radiatorHead()}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  auto states = extractStates(d, json::parse(R"({"preset":"schedule"})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.program, 1);
  states = extractStates(d, json::parse(R"({"preset":"boost"})"));
  EXPECT_DOUBLE_EQ(states[0].second.program, 0);

  ChannelCommand program = thermostatCommand(0, NAN, false);
  program.program = true;
  auto cmd = buildCommand(d, "current_heating_setpoint", program);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0], json::parse(R"({"preset":"schedule"})"));

  // A device without its own schedule cannot do it.
  json noProgram = radiatorHead();
  noProgram["definition"]["exposes"][3]["features"][3]["values"] = {"manual",
                                                                    "boost"};
  devices = parseBridgeDevices(json::array({noProgram}));
  ASSERT_EQ(devices.size(), 1u);
  EXPECT_TRUE(
      buildCommand(devices[0], "current_heating_setpoint", program).empty());
}

namespace {

// A light as zigbee2mqtt describes IKEA bulbs and strips (LED2104R3,
// LED2005R5, L2112): brightness, optionally color temperature and color.
json ikeaLight(const std::string &ieee, const std::string &name, bool colorTemp,
               bool color, const std::string &suffix = "") {
  json features = json::array();
  features.push_back({{"type", "binary"},
                      {"name", "state"},
                      {"property", "state" + suffix},
                      {"access", 7},
                      {"value_on", "ON"},
                      {"value_off", "OFF"},
                      {"value_toggle", "TOGGLE"}});
  features.push_back({{"type", "numeric"},
                      {"name", "brightness"},
                      {"property", "brightness" + suffix},
                      {"access", 7},
                      {"value_min", 0},
                      {"value_max", 254}});
  if (colorTemp) {
    features.push_back({{"type", "numeric"},
                        {"name", "color_temp"},
                        {"property", "color_temp" + suffix},
                        {"access", 7},
                        {"unit", "mired"},
                        {"value_min", 250},
                        {"value_max", 454}});
    features.push_back({{"type", "numeric"},
                        {"name", "color_temp_startup"},
                        {"property", "color_temp_startup" + suffix},
                        {"access", 7},
                        {"unit", "mired"},
                        {"value_min", 250},
                        {"value_max", 454}});
  }
  if (color) {
    features.push_back({{"type", "composite"},
                        {"name", "color_xy"},
                        {"property", "color" + suffix},
                        {"access", 7},
                        {"features", json::array({{{"type", "numeric"},
                                                   {"name", "x"},
                                                   {"property", "x"},
                                                   {"access", 7}},
                                                  {{"type", "numeric"},
                                                   {"name", "y"},
                                                   {"property", "y"},
                                                   {"access", 7}}})}});
  }
  json exposes = json::array();
  exposes.push_back({{"type", "light"}, {"features", features}});
  exposes.push_back({{"type", "enum"},
                     {"name", "effect"},
                     {"property", "effect"},
                     {"access", 2},
                     {"values", {"blink", "breathe", "okay"}}});
  exposes.push_back({{"type", "enum"},
                     {"name", "power_on_behavior"},
                     {"property", "power_on_behavior"},
                     {"access", 7},
                     {"values", {"off", "on", "toggle", "previous"}}});
  return {{"ieee_address", ieee},
          {"friendly_name", name},
          {"type", "Router"},
          {"power_source", "Mains (single phase)"},
          {"interview_completed", true},
          {"definition",
           {{"vendor", "IKEA"}, {"model", name}, {"exposes", exposes}}}};
}

}  // namespace

TEST(Z2mMapperTest, LightFunctionDependsOnFeatures) {
  json plain = ikeaLight("0x01", "on/off", false, false);
  plain["definition"]["exposes"][0]["features"].erase(1);  // no brightness
  auto devices = parseBridgeDevices(
      json::array({ikeaLight("0x02", "LED2104R3", false, false),
                   ikeaLight("0x03", "LED2005R5", true, false),
                   ikeaLight("0x04", "L2112", true, true),
                   ikeaLight("0x05", "RGB", false, true), plain}));
  ASSERT_EQ(devices.size(), 5u);
  const int32_t functions[] = {
      SUPLA_CHANNELFNC_DIMMER, SUPLA_CHANNELFNC_DIMMER_CCT,
      SUPLA_CHANNELFNC_DIMMER_CCT_AND_RGB, SUPLA_CHANNELFNC_RGBLIGHTING};
  for (int i = 0; i < 4; i++) {
    const auto &channels = devices[i].descriptor.channels;
    ASSERT_EQ(channels.size(), 1u) << devices[i].friendlyName;
    EXPECT_EQ(channels[0].kind, ChannelKind::Light);
    EXPECT_EQ(channels[0].key, "state");
    EXPECT_EQ(channels[0].caption, "światło");
    EXPECT_EQ(channels[0].defaultFunction, functions[i]);
  }
  // A light without brightness stays a light switch.
  const auto &channels = devices[4].descriptor.channels;
  ASSERT_EQ(channels.size(), 1u);
  EXPECT_EQ(channels[0].kind, ChannelKind::Relay);
  EXPECT_EQ(channels[0].defaultFunction, SUPLA_CHANNELFNC_LIGHTSWITCH);
}

TEST(Z2mMapperTest, LightStateAndCommands) {
  auto devices =
      parseBridgeDevices(json::array({ikeaLight("0x04", "L2112", true, true)}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];

  // White light: brightness 0..254 -> 0..100 %, 250..454 mired -> 100..0.
  auto states = extractStates(d, json::parse(R"({"state":"ON",
      "brightness":127,"color_temp":352,"color_mode":"color_temp",
      "color":{"x":0.4,"y":0.38}})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_EQ(states[0].first, "state");
  ChannelState s = states[0].second;
  EXPECT_DOUBLE_EQ(s.primary, 1);
  EXPECT_DOUBLE_EQ(s.brightness, 50);
  EXPECT_DOUBLE_EQ(s.colorBrightness, 0);
  EXPECT_DOUBLE_EQ(s.whiteTemperature, 50);
  EXPECT_FALSE(std::isnan(s.color));

  // Color light: the brightness is the color brightness; x/y -> RGB.
  states = extractStates(d, json::parse(R"({"state":"ON","brightness":254,
      "color_mode":"xy","color":{"x":0.64,"y":0.33}})"));
  ASSERT_EQ(states.size(), 1u);
  s = states[0].second;
  EXPECT_DOUBLE_EQ(s.brightness, 0);
  EXPECT_DOUBLE_EQ(s.colorBrightness, 100);
  int rgb = static_cast<int>(s.color);
  EXPECT_EQ(rgb >> 16, 255);         // red
  EXPECT_LT((rgb >> 8) & 0xFF, 10);  // no green
  EXPECT_LT(rgb & 0xFF, 10);         // no blue

  // The lowest brightness is still on.
  states = extractStates(d, json::parse(R"({"state":"OFF","brightness":1})"));
  EXPECT_DOUBLE_EQ(states[0].second.primary, 0);
  EXPECT_DOUBLE_EQ(states[0].second.brightness, 1);

  ChannelCommand on;
  on.type = ChannelCommand::Type::TurnOn;
  auto messages = buildCommand(d, "state", on);
  ASSERT_EQ(messages.size(), 1u);
  EXPECT_EQ(messages[0], json::parse(R"({"state":"ON"})"));

  ChannelCommand white;
  white.type = ChannelCommand::Type::SetLight;
  white.brightness = 50;
  white.whiteTemperature = 0;
  messages = buildCommand(d, "state", white);
  ASSERT_EQ(messages.size(), 1u);
  EXPECT_EQ(messages[0], json::parse(
                             R"({"state":"ON","brightness":127,
                                 "color_temp":454})"));

  ChannelCommand color;
  color.type = ChannelCommand::Type::SetLight;
  color.brightness = 1;
  color.color = 0xFF8000;
  messages = buildCommand(d, "state", color);
  ASSERT_EQ(messages.size(), 1u);
  EXPECT_EQ(messages[0], json::parse(R"({"state":"ON","brightness":3,
      "color":{"r":255,"g":128,"b":0}})"));
}

TEST(Z2mMapperTest, LightEndpointsAndHueSaturation) {
  json light = ikeaLight("0x06", "Dual", false, true, "_l1");
  light["definition"]["exposes"][0]["features"][2]["name"] = "color_hs";
  auto devices = parseBridgeDevices(json::array({light}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 1u);
  EXPECT_EQ(d.descriptor.channels[0].key, "state_l1");
  EXPECT_EQ(d.descriptor.channels[0].caption, "światło L1");
  auto states = extractStates(d, json::parse(R"({"state_l1":"ON",
      "brightness_l1":254,"color_mode_l1":"hs",
      "color_l1":{"hue":240,"saturation":100,"x":0.15,"y":0.06}})"));
  ASSERT_EQ(states.size(), 1u);
  EXPECT_DOUBLE_EQ(states[0].second.colorBrightness, 100);
  EXPECT_DOUBLE_EQ(states[0].second.color, 0x0000FF);
  ChannelCommand off;
  off.type = ChannelCommand::Type::TurnOff;
  auto messages = buildCommand(d, "state_l1", off);
  ASSERT_EQ(messages.size(), 1u);
  EXPECT_EQ(messages[0], json::parse(R"({"state_l1":"OFF"})"));
}

TEST(Z2mMapperTest, OnOffRemoteHasTwoButtons) {
  // IKEA RODRET E2201.
  json remote = json::parse(R"({
    "ieee_address": "0x0000000000002201", "friendly_name": "Pilot",
    "type": "EndDevice", "power_source": "Battery",
    "interview_completed": true,
    "definition": {"vendor": "IKEA", "model": "E2201", "exposes": [
      {"type": "enum", "name": "identify", "property": "identify",
       "access": 2, "values": ["identify"]},
      {"type": "numeric", "name": "battery", "property": "battery",
       "access": 5, "unit": "%"},
      {"type": "numeric", "name": "voltage", "property": "voltage",
       "access": 5, "unit": "mV"},
      {"type": "enum", "name": "action", "property": "action", "access": 1,
       "values": ["on", "off", "brightness_move_up", "brightness_move_down",
                  "brightness_stop"]}]}})");
  auto devices = parseBridgeDevices(json::array({remote}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 2u);
  EXPECT_EQ(d.descriptor.channels[0].key, "action_on");
  EXPECT_EQ(d.descriptor.channels[0].caption, "przycisk włącz");
  EXPECT_EQ(d.descriptor.channels[1].key, "action_off");
  EXPECT_EQ(d.descriptor.channels[1].caption, "przycisk wyłącz");
  for (const auto &c : d.descriptor.channels) {
    EXPECT_EQ(c.kind, ChannelKind::ActionTrigger);
    EXPECT_EQ(c.actionCaps,
              SUPLA_ACTION_CAP_SHORT_PRESS_x1 | SUPLA_ACTION_CAP_HOLD);
  }
  using Actions = std::vector<std::pair<std::string, uint32_t>>;
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"on"})")),
            (Actions{{"action_on", SUPLA_ACTION_CAP_SHORT_PRESS_x1}}));
  EXPECT_EQ(
      extractActions(d, json::parse(R"({"action":"brightness_move_down"})")),
      (Actions{{"action_off", SUPLA_ACTION_CAP_HOLD}}));
  EXPECT_TRUE(extractActions(d, json::parse(R"({"action":"brightness_stop"})"))
                  .empty());
}

TEST(Z2mMapperTest, ShortcutButtonWithPressAndRelease) {
  // IKEA SOMRIG E2213.
  json remote = deviceWithExposes(json::array({actionExpose(
      {"1_initial_press", "1_long_press", "1_short_release", "1_long_release",
       "1_double_press", "2_initial_press", "2_long_press", "2_short_release",
       "2_long_release", "2_double_press"})}));
  auto devices = parseBridgeDevices(json::array({remote}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 2u);
  EXPECT_EQ(d.descriptor.channels[0].key, "action_1");
  EXPECT_EQ(d.descriptor.channels[1].key, "action_2");
  EXPECT_EQ(d.descriptor.channels[1].caption, "przycisk 2");
  EXPECT_EQ(d.descriptor.channels[1].actionCaps,
            uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1 |
                     SUPLA_ACTION_CAP_SHORT_PRESS_x2 | SUPLA_ACTION_CAP_HOLD});
  using Actions = std::vector<std::pair<std::string, uint32_t>>;
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"2_short_release"})")),
            (Actions{{"action_2", SUPLA_ACTION_CAP_SHORT_PRESS_x1}}));
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"1_long_press"})")),
            (Actions{{"action_1", SUPLA_ACTION_CAP_HOLD}}));
  EXPECT_TRUE(extractActions(d, json::parse(R"({"action":"1_initial_press"})"))
                  .empty());
  EXPECT_TRUE(
      extractActions(d, json::parse(R"({"action":"1_long_release"})")).empty());
}

TEST(Z2mMapperTest, SoundRemoteHasNamedButtons) {
  // IKEA SYMFONISK E2123.
  json remote = deviceWithExposes(json::array({actionExpose(
      {"toggle", "track_previous", "track_next", "volume_up", "volume_down",
       "volume_up_hold", "volume_down_hold", "dots_1_initial_press",
       "dots_1_long_press", "dots_1_short_release", "dots_1_long_release",
       "dots_1_double_press", "dots_2_initial_press", "dots_2_long_press",
       "dots_2_short_release", "dots_2_long_release",
       "dots_2_double_press"})}));
  auto devices = parseBridgeDevices(json::array({remote}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  std::vector<std::string> keys;
  for (const auto &c : d.descriptor.channels) keys.push_back(c.key);
  EXPECT_EQ(keys, (std::vector<std::string>{
                      "action_1", "action_2", "action_toggle",
                      "action_volume_up", "action_volume_down",
                      "action_track_previous", "action_track_next"}));
  EXPECT_EQ(d.descriptor.channels[2].caption, "przycisk przełącz");
  EXPECT_EQ(d.descriptor.channels[2].actionCaps,
            uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1});
  EXPECT_EQ(d.descriptor.channels[3].actionCaps,
            uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1 | SUPLA_ACTION_CAP_HOLD});
  using Actions = std::vector<std::pair<std::string, uint32_t>>;
  EXPECT_EQ(
      extractActions(d, json::parse(R"({"action":"dots_2_double_press"})")),
      (Actions{{"action_2", SUPLA_ACTION_CAP_SHORT_PRESS_x2}}));
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"volume_down_hold"})")),
            (Actions{{"action_volume_down", SUPLA_ACTION_CAP_HOLD}}));
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"toggle"})")),
            (Actions{{"action_toggle", SUPLA_ACTION_CAP_SHORT_PRESS_x1}}));
}

TEST(Z2mMapperTest, OnOffRemoteWithArrows) {
  // IKEA STYRBAR E2001: the on/off buttons stay first, the arrows follow.
  json remote = deviceWithExposes(json::array(
      {actionExpose({"on", "off", "brightness_move_up", "brightness_move_down",
                     "brightness_stop", "arrow_left_click", "arrow_left_hold",
                     "arrow_left_release", "arrow_right_click",
                     "arrow_right_hold", "arrow_right_release"})}));
  auto devices = parseBridgeDevices(json::array({remote}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  std::vector<std::string> keys;
  for (const auto &c : d.descriptor.channels) keys.push_back(c.key);
  EXPECT_EQ(keys, (std::vector<std::string>{"action_on", "action_off",
                                            "action_arrow_left",
                                            "action_arrow_right"}));
  EXPECT_EQ(d.descriptor.channels[2].caption, "strzałka w lewo");
  EXPECT_EQ(d.descriptor.channels[3].actionCaps,
            uint32_t{SUPLA_ACTION_CAP_SHORT_PRESS_x1 | SUPLA_ACTION_CAP_HOLD});
  using Actions = std::vector<std::pair<std::string, uint32_t>>;
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"arrow_right_hold"})")),
            (Actions{{"action_arrow_right", SUPLA_ACTION_CAP_HOLD}}));
  EXPECT_EQ(extractActions(d, json::parse(R"({"action":"arrow_left_click"})")),
            (Actions{{"action_arrow_left", SUPLA_ACTION_CAP_SHORT_PRESS_x1}}));
  EXPECT_TRUE(
      extractActions(d, json::parse(R"({"action":"arrow_left_release"})"))
          .empty());
}

namespace {

// SONOFF SNZB-09P (exposes as in zigbee2mqtt, chime sounds shortened).
json siren() {
  return deviceWithExposes(json::parse(R"([
    {"type": "binary", "name": "siren_on", "property": "siren_on",
     "access": 2, "value_on": "ON", "value_off": "OFF"},
    {"type": "enum", "name": "power_supply_mode",
     "property": "power_supply_mode", "access": 1,
     "values": ["battery", "external"]},
    {"type": "numeric", "name": "battery", "property": "battery",
     "unit": "%", "access": 1},
    {"type": "binary", "name": "alarm_sound_enable",
     "property": "alarm_sound_enable", "access": 7,
     "value_on": "ON", "value_off": "OFF"},
    {"type": "binary", "name": "tamper", "property": "tamper",
     "access": 1, "value_on": true, "value_off": false},
    {"type": "enum", "name": "alarm_sound_type",
     "property": "alarm_sound_type", "access": 7,
     "values": ["siren_classic", "chime_doorbell", "new_sound"]},
    {"type": "numeric", "name": "alarm_duration",
     "property": "alarm_duration", "unit": "s", "access": 7,
     "value_min": 1, "value_max": 900}
  ])"));
}

}  // namespace

TEST(Z2mMapperTest, SirenHasChannelPerSound) {
  auto devices = parseBridgeDevices(json::array({siren()}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  ASSERT_EQ(d.descriptor.channels.size(), 4u);
  const auto &ch = d.descriptor.channels;
  EXPECT_EQ(ch[0].key, "siren_on");
  EXPECT_EQ(ch[0].caption, "syrena");
  EXPECT_EQ(ch[1].key, "siren_on:siren_classic");
  EXPECT_EQ(ch[1].caption, "syrena: syrena klasyczna");
  EXPECT_EQ(ch[2].key, "siren_on:chime_doorbell");
  EXPECT_EQ(ch[2].caption, "syrena: dzwonek do drzwi");
  EXPECT_EQ(ch[3].key, "siren_on:new_sound");
  EXPECT_EQ(ch[3].caption, "syrena: new_sound");
  for (const auto &c : ch) {
    EXPECT_EQ(c.kind, ChannelKind::Relay);
    EXPECT_EQ(c.defaultFunction, SUPLA_CHANNELFNC_POWERSWITCH);
    EXPECT_EQ(c.countdownMaxMs, 0u);  // alarm_duration is not a timer
  }

  // The sound channel sets its sound in the same message, before turning
  // the siren on.
  ChannelCommand on;
  on.type = ChannelCommand::Type::TurnOn;
  auto cmd = buildCommand(d, "siren_on:chime_doorbell", on);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0].dump(),
            R"({"alarm_sound_type":"chime_doorbell","siren_on":"ON"})");
  cmd = buildCommand(d, "siren_on", on);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0].dump(), R"({"siren_on":"ON"})");
  ChannelCommand off;
  off.type = ChannelCommand::Type::TurnOff;
  cmd = buildCommand(d, "siren_on:siren_classic", off);
  ASSERT_EQ(cmd.size(), 1u);
  EXPECT_EQ(cmd[0].dump(), R"({"siren_on":"OFF"})");
}

TEST(Z2mMapperTest, SirenStateFollowsSound) {
  auto devices = parseBridgeDevices(json::array({siren()}));
  ASSERT_EQ(devices.size(), 1u);
  auto value = [&](const json &payload, const std::string &key) {
    for (const auto &[k, s] : extractStates(devices[0], payload)) {
      if (k == key) return s.primary;
    }
    return -1.0;
  };
  json payload = json::parse(
      R"({"siren_on":"ON","alarm_sound_type":"chime_doorbell","battery":90})");
  EXPECT_EQ(value(payload, "siren_on"), 1);
  EXPECT_EQ(value(payload, "siren_on:chime_doorbell"), 1);
  EXPECT_EQ(value(payload, "siren_on:siren_classic"), 0);
  payload["siren_on"] = "OFF";
  EXPECT_EQ(value(payload, "siren_on"), 0);
  EXPECT_EQ(value(payload, "siren_on:chime_doorbell"), 0);
  // zigbee2mqtt has no "siren_on" until the siren sounded once.
  payload = json::parse(R"({"alarm_sound_type":"siren_classic"})");
  EXPECT_EQ(value(payload, "siren_on"), 0);
  EXPECT_EQ(value(payload, "siren_on:siren_classic"), 0);
}

TEST(Z2mMapperTest, SirenWithoutSoundsHasOneChannel) {
  json dev = siren();
  json &exposes = dev["definition"]["exposes"];
  exposes.erase(5);
  auto devices = parseBridgeDevices(json::array({dev}));
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices[0].descriptor.channels.size(), 1u);
  EXPECT_EQ(devices[0].descriptor.channels[0].key, "siren_on");
}

TEST(Z2mMapperTest, ExternalTemperatureForHeadsWithRemoteSensor) {
  // A head without a remote sensor input.
  auto plain = parseBridgeDevices(json::array({radiatorHead()}));
  ASSERT_EQ(plain.size(), 1u);
  EXPECT_EQ(externalTemperatureBinding(plain[0]), nullptr);
  EXPECT_FALSE(buildExternalTemperature(plain[0], 21, json()));

  // Aqara SRTS-A01.
  json head = radiatorHead();
  json &exposes = head["definition"]["exposes"];
  exposes.push_back(json::parse(R"({"type": "enum", "name": "sensor",
      "property": "sensor", "access": 3, "values": ["internal", "external"]})"));
  exposes.push_back(json::parse(R"({"type": "numeric",
      "name": "external_temperature_input",
      "property": "external_temperature_input", "unit": "°C", "access": 7,
      "value_min": 0, "value_max": 55})"));
  auto devices = parseBridgeDevices(json::array({head}));
  ASSERT_EQ(devices.size(), 1u);
  const Device &d = devices[0];
  // The channel layout does not change.
  ASSERT_EQ(d.descriptor.channels.size(), 2u);
  ASSERT_NE(externalTemperatureBinding(d), nullptr);

  // Unknown or internal sensor: switched to the external one, after the
  // temperature is set.
  auto set = buildExternalTemperature(d, 21.37, json());
  ASSERT_TRUE(set);
  EXPECT_EQ(set->dump(),
            R"({"external_temperature_input":21.4,"sensor":"external"})");
  set = buildExternalTemperature(d, 21.37,
                                 json::parse(R"({"sensor":"internal"})"));
  ASSERT_TRUE(set);
  EXPECT_TRUE(set->contains("sensor"));
  set =
      buildExternalTemperature(d, 19, json::parse(R"({"sensor":"external"})"));
  ASSERT_TRUE(set);
  EXPECT_EQ(set->dump(), R"({"external_temperature_input":19.0})");
  EXPECT_FALSE(buildExternalTemperature(d, NAN, json()));
}
