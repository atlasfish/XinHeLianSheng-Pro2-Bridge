#include <stdio.h>
#include <stdlib.h>

#include "ble_lifecycle.h"

static void expect(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "ble_lifecycle_test failed: %s\n", message);
        exit(1);
    }
}

int main(void)
{
    ble_lifecycle_t lifecycle;
    ble_lifecycle_init(&lifecycle);

    expect(ble_lifecycle_request_reconnect(&lifecycle) == BLE_LIFECYCLE_START_SCAN,
           "first reconnect must start one scan");
    uint32_t scan_generation = lifecycle.generation;
    expect(ble_lifecycle_request_reconnect(&lifecycle) == BLE_LIFECYCLE_DEDUPED,
           "duplicate reconnect must be deduped");
    expect(lifecycle.generation == scan_generation,
           "deduped reconnect must not start a new generation");

    expect(ble_lifecycle_request_connect(&lifecycle) == BLE_LIFECYCLE_CANCEL_SCAN,
           "connect while scanning must cancel and defer");
    expect(lifecycle.state == BLE_STATE_CANCELING_SCAN,
           "scan cancellation must remain pending until DISC_COMPLETE");
    expect(ble_lifecycle_on_scan_complete(&lifecycle, scan_generation, true) ==
               BLE_LIFECYCLE_START_CONNECT,
           "target and scan completion must start exactly one connect");
    uint32_t connect_generation = lifecycle.generation;
    expect(ble_lifecycle_on_scan_complete(&lifecycle, scan_generation, true) ==
               BLE_LIFECYCLE_IGNORED_LATE_EVENT,
           "late scan completion must be ignored");

    ble_lifecycle_set_auto(&lifecycle, true);
    expect(ble_lifecycle_on_connect_complete(&lifecycle, connect_generation, false) ==
               BLE_LIFECYCLE_START_SCAN,
           "failed connect with auto enabled must schedule one retry scan");
    expect(ble_lifecycle_request_reconnect(&lifecycle) == BLE_LIFECYCLE_DEDUPED,
           "manual reconnect during retry scan must be deduped");

    ble_lifecycle_set_auto(&lifecycle, false);
    expect(ble_lifecycle_request_disconnect(&lifecycle) == BLE_LIFECYCLE_CANCEL_SCAN,
           "auto off followed by disconnect must cancel the scan");
    uint32_t stopped_generation = lifecycle.generation;
    expect(ble_lifecycle_on_scan_complete(&lifecycle, stopped_generation, false) ==
               BLE_LIFECYCLE_NONE,
           "completed cancellation with auto off must return idle without retry");
    expect(lifecycle.state == BLE_STATE_IDLE,
           "auto off cancellation must settle at idle");

    expect(ble_lifecycle_request_connect(&lifecycle) == BLE_LIFECYCLE_START_CONNECT,
           "idle connect must start");
    connect_generation = lifecycle.generation;
    expect(ble_lifecycle_request_disconnect(&lifecycle) == BLE_LIFECYCLE_CANCEL_CONNECT,
           "disconnect while connecting must cancel the connection attempt");
    expect(ble_lifecycle_on_connect_complete(&lifecycle, connect_generation - 1, true) ==
               BLE_LIFECYCLE_IGNORED_LATE_EVENT,
           "stale successful connection callback must be ignored");
    expect(ble_lifecycle_on_connect_complete(&lifecycle, connect_generation, true) ==
               BLE_LIFECYCLE_NONE,
           "completion of a canceled connection must only settle the state");
    expect(lifecycle.state == BLE_STATE_IDLE,
           "canceled connection completion must return idle");

    puts("ble_lifecycle_test: passed");
    return 0;
}
