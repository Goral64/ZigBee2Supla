// SPDX-License-Identifier: GPL-2.0-or-later
//
// Supla protocol versions supported by zigbee2supla.
// Changing any of these values affects all devices registered in Supla.
#pragma once

namespace z2s {

// Lowest protocol version zigbee2supla can use:
//  - registration uses SUPLA_DS_CALL_REGISTER_DEVICE_G (protocol >= 25),
//  - binary sensors use SUPLA_CHANNELFNC_MOTION_SENSOR, _FLOOD_SENSOR and
//    _BINARY_SENSOR as default functions (protocol >= 27),
//  - lights declare their functions in RGBW_FuncList and use
//    SUPLA_CHANNELFNC_DIMMER_CCT and _DIMMER_CCT_AND_RGB (protocol >= 28).
constexpr int kMinProtoVersion = 28;

// Version used when the configuration does not specify one.
constexpr int kDefaultProtoVersion = 28;

// Highest protocol version allowed in the configuration. Protocol 30 adds
// SupLAN and remote channel states, which zigbee2supla does not handle.
constexpr int kMaxProtoVersion = 29;

// Highest SUPLA_PROTO_VERSION of the vendored supla-common that was reviewed
// and tested with zigbee2supla. tests/proto_contract_test.cpp fails when
// third_party/supla-common is updated to a newer protocol, until the new
// version is reviewed (tests/proto_contract_test.cpp).
constexpr int kReviewedProtoVersion = 30;

}  // namespace z2s
