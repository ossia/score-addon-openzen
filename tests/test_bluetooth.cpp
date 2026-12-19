// Classic Bluetooth on Linux goes through libbluetooth (BlueZ), which is
// opened at run time: score must start and list sensors on a system that
// does not have it, or has an incomplete one, and only lose the Bluetooth
// transport there.
#include "io/IoManager.h"
#include "io/systems/BluetoothSystem.h"
#include "io/systems/TestSensorSystem.h"
#include "utility/bluetooth-serial-port/linux/LibBluetooth.h"

#include <catch2/catch_test_macros.hpp>

#include <dlfcn.h>

#include <array>
#include <cstdlib>
#include <string>

namespace
{
// Every BlueZ function OpenZen calls.
constexpr std::array bluez_api{
    "ba2str",
    "str2ba",
    "hci_get_route",
    "hci_open_dev",
    "hci_inquiry",
    "hci_read_remote_name",
    "sdp_connect",
    "sdp_close",
    "sdp_uuid16_create",
    "sdp_list_append",
    "sdp_list_free",
    "sdp_service_search_attr_req",
    "sdp_get_access_protos",
    "sdp_uuid_to_proto",
    "sdp_record_free"};

// What the loader finds for libbluetooth.so.3, checked independently of
// LibBluetooth.
struct system_library
{
  bool opened{};
  bool complete{};
};

system_library probe_system_library()
{
  system_library res;
  void* h = dlopen("libbluetooth.so.3", RTLD_NOW | RTLD_LOCAL);
  if(!h)
    return res;
  res.opened = true;
  res.complete = true;
  for(const char* name : bluez_api)
    res.complete = res.complete && dlsym(h, name) != nullptr;
  dlclose(h);
  return res;
}

bool expect_partial_library()
{
  return std::getenv("SCORE_OPENZEN_TEST_EXPECT_PARTIAL_LIBBLUETOOTH") != nullptr;
}
}

TEST_CASE("A missing libbluetooth leaves Bluetooth unavailable", "[bluetooth]")
{
  const zen::bluez::LibBluetooth lib{"libscore-openzen-test-no-such-bluetooth.so.3"};
  CHECK_FALSE(lib.available());
  CHECK(lib.hci_get_route == nullptr);
  CHECK(lib.sdp_connect == nullptr);
}

TEST_CASE("A libbluetooth without the whole API leaves Bluetooth unavailable", "[bluetooth]")
{
  // Exports ba2str only.
  void* h = dlopen(SCORE_OPENZEN_TEST_PARTIAL_LIBBLUETOOTH, RTLD_NOW | RTLD_LOCAL);
  REQUIRE(h);
  CHECK(dlsym(h, "ba2str"));
  CHECK_FALSE(dlsym(h, "sdp_connect"));
  dlclose(h);

  const zen::bluez::LibBluetooth lib{SCORE_OPENZEN_TEST_PARTIAL_LIBBLUETOOTH};
  CHECK_FALSE(lib.available());
}

TEST_CASE("The libbluetooth the loader finds is the one expected here", "[bluetooth]")
{
  // The partial-library ctest entry puts the ba2str-only library first on the
  // loader path: make sure that is what is exercised, not a skipped case.
  if(!expect_partial_library())
    SKIP("not the partial-library run");
  const auto sys = probe_system_library();
  CHECK(sys.opened);
  CHECK_FALSE(sys.complete);
}

TEST_CASE("A complete libbluetooth resolves every entry point", "[bluetooth]")
{
  const auto sys = probe_system_library();
  if(!sys.opened)
    SKIP("libbluetooth.so.3 cannot be opened here");
  if(!sys.complete)
    SKIP("the libbluetooth.so.3 found here does not export the whole BlueZ API");

  const zen::bluez::LibBluetooth lib{"libbluetooth.so.3"};
  REQUIRE(lib.available());
  CHECK(lib.ba2str);
  CHECK(lib.str2ba);
  CHECK(lib.hci_get_route);
  CHECK(lib.hci_open_dev);
  CHECK(lib.hci_inquiry);
  CHECK(lib.hci_read_remote_name);
  CHECK(lib.sdp_connect);
  CHECK(lib.sdp_close);
  CHECK(lib.sdp_uuid16_create);
  CHECK(lib.sdp_list_append);
  CHECK(lib.sdp_list_free);
  CHECK(lib.sdp_service_search_attr_req);
  CHECK(lib.sdp_get_access_protos);
  CHECK(lib.sdp_uuid_to_proto);
  CHECK(lib.sdp_record_free);

  // A call through the table works: round-trip an address.
  bdaddr_t addr{};
  REQUIRE(lib.str2ba("01:23:45:67:89:AB", &addr) == 0);
  char text[19]{};
  lib.ba2str(&addr, text);
  CHECK(std::string{text} == "01:23:45:67:89:AB");
}

TEST_CASE("The Bluetooth system is registered only with a complete libbluetooth", "[bluetooth]")
{
  const auto sys = probe_system_library();

  zen::BluetoothSystem system;
  CHECK(system.available() == sys.complete);
  CHECK(zen::bluez::LibBluetooth::instance().available() == sys.complete);

  // What SensorManager does at start-up.
  auto& io = zen::IoManager::get();
  io.initialize();
  CHECK(io.getIoSystem(zen::BluetoothSystem::KEY).has_value() == sys.complete);
  // The other transports do not depend on it.
  CHECK(io.getIoSystem(zen::TestSensorSystem::KEY).has_value());
}
