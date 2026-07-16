#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BLE_STATE_IDLE = 0,
    BLE_STATE_SCANNING,
    BLE_STATE_CANCELING_SCAN,
    BLE_STATE_CONNECTING,
    BLE_STATE_CONNECTED,
    BLE_STATE_DISCONNECTING
} ble_state_t;

typedef enum {
    BLE_LIFECYCLE_NONE = 0,
    BLE_LIFECYCLE_START_SCAN,
    BLE_LIFECYCLE_CANCEL_SCAN,
    BLE_LIFECYCLE_START_CONNECT,
    BLE_LIFECYCLE_CANCEL_CONNECT,
    BLE_LIFECYCLE_TERMINATE_LINK,
    BLE_LIFECYCLE_DEDUPED,
    BLE_LIFECYCLE_IGNORED_LATE_EVENT
} ble_lifecycle_action_t;

typedef struct {
    ble_state_t state;
    ble_lifecycle_action_t pending_action;
    uint32_t generation;
    uint32_t deduped_count;
    bool auto_reconnect;
} ble_lifecycle_t;

void ble_lifecycle_init(ble_lifecycle_t *lifecycle);
ble_lifecycle_action_t ble_lifecycle_request_reconnect(ble_lifecycle_t *lifecycle);
ble_lifecycle_action_t ble_lifecycle_request_connect(ble_lifecycle_t *lifecycle);
ble_lifecycle_action_t ble_lifecycle_request_disconnect(ble_lifecycle_t *lifecycle);
ble_lifecycle_action_t ble_lifecycle_on_scan_cancelled(ble_lifecycle_t *lifecycle);
ble_lifecycle_action_t ble_lifecycle_on_scan_complete(ble_lifecycle_t *lifecycle,
                                                       uint32_t event_generation,
                                                       bool target_available);
ble_lifecycle_action_t ble_lifecycle_on_connect_complete(ble_lifecycle_t *lifecycle,
                                                          uint32_t event_generation,
                                                          bool succeeded);
void ble_lifecycle_set_auto(ble_lifecycle_t *lifecycle, bool enabled);
