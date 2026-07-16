#include "ble_lifecycle.h"

static ble_lifecycle_action_t dedupe(ble_lifecycle_t *lifecycle)
{
    lifecycle->deduped_count++;
    return BLE_LIFECYCLE_DEDUPED;
}

void ble_lifecycle_init(ble_lifecycle_t *lifecycle)
{
    if (!lifecycle) return;
    lifecycle->state = BLE_STATE_IDLE;
    lifecycle->pending_action = BLE_LIFECYCLE_NONE;
    lifecycle->generation = 0;
    lifecycle->deduped_count = 0;
    lifecycle->auto_reconnect = false;
}

ble_lifecycle_action_t ble_lifecycle_request_reconnect(ble_lifecycle_t *lifecycle)
{
    if (!lifecycle) return BLE_LIFECYCLE_NONE;
    if (lifecycle->state != BLE_STATE_IDLE) return dedupe(lifecycle);
    lifecycle->generation++;
    lifecycle->state = BLE_STATE_SCANNING;
    return BLE_LIFECYCLE_START_SCAN;
}

ble_lifecycle_action_t ble_lifecycle_request_connect(ble_lifecycle_t *lifecycle)
{
    if (!lifecycle) return BLE_LIFECYCLE_NONE;
    if (lifecycle->state == BLE_STATE_SCANNING) {
        lifecycle->state = BLE_STATE_CANCELING_SCAN;
        lifecycle->pending_action = BLE_LIFECYCLE_START_CONNECT;
        return BLE_LIFECYCLE_CANCEL_SCAN;
    }
    if (lifecycle->state != BLE_STATE_IDLE) return dedupe(lifecycle);
    lifecycle->generation++;
    lifecycle->state = BLE_STATE_CONNECTING;
    return BLE_LIFECYCLE_START_CONNECT;
}

ble_lifecycle_action_t ble_lifecycle_request_disconnect(ble_lifecycle_t *lifecycle)
{
    if (!lifecycle) return BLE_LIFECYCLE_NONE;
    lifecycle->pending_action = BLE_LIFECYCLE_NONE;
    switch (lifecycle->state) {
    case BLE_STATE_SCANNING:
        lifecycle->state = BLE_STATE_CANCELING_SCAN;
        return BLE_LIFECYCLE_CANCEL_SCAN;
    case BLE_STATE_CONNECTING:
        lifecycle->state = BLE_STATE_DISCONNECTING;
        return BLE_LIFECYCLE_CANCEL_CONNECT;
    case BLE_STATE_CONNECTED:
        lifecycle->state = BLE_STATE_DISCONNECTING;
        return BLE_LIFECYCLE_TERMINATE_LINK;
    case BLE_STATE_CANCELING_SCAN:
    case BLE_STATE_DISCONNECTING:
        return dedupe(lifecycle);
    case BLE_STATE_IDLE:
    default:
        return BLE_LIFECYCLE_NONE;
    }
}

ble_lifecycle_action_t ble_lifecycle_on_scan_cancelled(ble_lifecycle_t *lifecycle)
{
    if (!lifecycle || lifecycle->state != BLE_STATE_CANCELING_SCAN) {
        return BLE_LIFECYCLE_IGNORED_LATE_EVENT;
    }
    bool connect = lifecycle->pending_action == BLE_LIFECYCLE_START_CONNECT;
    lifecycle->pending_action = BLE_LIFECYCLE_NONE;
    if (connect) {
        lifecycle->generation++;
        lifecycle->state = BLE_STATE_CONNECTING;
        return BLE_LIFECYCLE_START_CONNECT;
    }
    lifecycle->state = BLE_STATE_IDLE;
    return BLE_LIFECYCLE_NONE;
}

ble_lifecycle_action_t ble_lifecycle_on_scan_complete(ble_lifecycle_t *lifecycle,
                                                       uint32_t event_generation,
                                                       bool target_available)
{
    if (!lifecycle) return BLE_LIFECYCLE_NONE;
    if (event_generation != lifecycle->generation) {
        return BLE_LIFECYCLE_IGNORED_LATE_EVENT;
    }
    bool connect = lifecycle->pending_action == BLE_LIFECYCLE_START_CONNECT || target_available;
    lifecycle->pending_action = BLE_LIFECYCLE_NONE;
    if (connect) {
        lifecycle->generation++;
        lifecycle->state = BLE_STATE_CONNECTING;
        return BLE_LIFECYCLE_START_CONNECT;
    }
    lifecycle->state = BLE_STATE_IDLE;
    return BLE_LIFECYCLE_NONE;
}

ble_lifecycle_action_t ble_lifecycle_on_connect_complete(ble_lifecycle_t *lifecycle,
                                                          uint32_t event_generation,
                                                          bool succeeded)
{
    if (!lifecycle) return BLE_LIFECYCLE_NONE;
    if (event_generation != lifecycle->generation) {
        return BLE_LIFECYCLE_IGNORED_LATE_EVENT;
    }
    if (lifecycle->state == BLE_STATE_DISCONNECTING) {
        lifecycle->state = BLE_STATE_IDLE;
        return BLE_LIFECYCLE_NONE;
    }
    lifecycle->state = succeeded ? BLE_STATE_CONNECTED : BLE_STATE_IDLE;
    if (!succeeded && lifecycle->auto_reconnect) {
        lifecycle->generation++;
        lifecycle->state = BLE_STATE_SCANNING;
        return BLE_LIFECYCLE_START_SCAN;
    }
    return BLE_LIFECYCLE_NONE;
}

void ble_lifecycle_set_auto(ble_lifecycle_t *lifecycle, bool enabled)
{
    if (!lifecycle) return;
    lifecycle->auto_reconnect = enabled;
    if (!enabled) lifecycle->pending_action = BLE_LIFECYCLE_NONE;
}
