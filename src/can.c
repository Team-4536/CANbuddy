#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/can.h>

#include "zbus_can.h"

#define LOG_LEVEL LOG_LEVEL_DBG
LOG_MODULE_REGISTER(can);

#define CAN_NODE DT_ALIAS(mycan)
static const struct device *const can = DEVICE_DT_GET(CAN_NODE);

#define CANID_TYPE(id) ((id >> 24) & 0x1f)
#define CANID_TYPE_ROBOT 1

#define CANID_MFG(id) ((id >> 16) & 0xff)
#define CANID_MFG_NI 1

#define CANID_API(id) ((id >> 10) & 0x3f)
#define CANID_INDEX(id) ((id >> 6) & 0xf)
#define CANID_DEVICE(id) (id & 0x3f)

#define CANID_MAKE(type, mfg, api, idx, no)      \
  ((type & 0x1f) << 24) | ((mfg & 0xff) << 16) | \
      ((api & 0x3f) << 10) | ((idx & 0xf) << 6) | (no & 0x3f)

// copy the raw payload; it's binary, so zero bytes are data, not terminators
static void copy_payload(struct zbus_can_msg *msg, const struct can_frame *frame)
{
  memcpy(msg->data, frame->data,
         MIN(can_dlc_to_bytes(frame->dlc), sizeof(msg->data)));
}

// frames that couldn't be published to zbus; reported from can_loop
static atomic_t dropped;

static void publish(uint8_t source, const struct can_frame *frame)
{
  struct zbus_can_msg msg = {
      .source = source
  };
  copy_payload(&msg, frame);
  if (zbus_chan_pub(&zbus_can, &msg, K_NO_WAIT) != 0)
  {
    atomic_inc(&dropped);
  }
}

void rx_led(const struct device *dev, struct can_frame *frame, void *user_data)
{
  publish(CAN_SOURCE_TEAM, frame);
}

void rx_rio(const struct device *dev, struct can_frame *frame, void *user_data)
{
  publish(CAN_SOURCE_RIO, frame);
}

static const char *state_name(enum can_state state)
{
  switch (state)
  {
  case CAN_STATE_ERROR_ACTIVE:
    return "error-active";
  case CAN_STATE_ERROR_WARNING:
    return "error-warning";
  case CAN_STATE_ERROR_PASSIVE:
    return "error-passive";
  case CAN_STATE_BUS_OFF:
    return "bus-off";
  case CAN_STATE_STOPPED:
    return "stopped";
  default:
    return "unknown";
  }
}

void can_loop()
{
  while (true)
  {
    if (!device_is_ready(can))
    {
      LOG_INF("can device is not ready");
    }

    break;

    k_msleep(1000);
  }
  LOG_INF("can ready");

  int err = can_set_bitrate(can, 1000000);
  LOG_INF("bitrate %d", err);

  struct can_filter filter_robo = {
      CANID_MAKE(CANID_TYPE_ROBOT, CANID_MFG_NI, 0, 0, 0),
      CANID_MAKE(0x1f, 0xff, 0, 0, 0),
      CAN_FILTER_IDE};

  struct can_filter filter_team = {
      CANID_MAKE(10, 8, 0, 0, 0),
      CANID_MAKE(0x1f, 0xff, 0, 0, 0),
      //    CANID_MAKE(0, 0, 0, 0, 0),
      CAN_FILTER_IDE};

  err = can_start(can);
  LOG_INF("start %d", err);

  err = can_add_rx_filter(can,
                          &rx_rio,
                          "roborio",
                          &filter_robo);
  LOG_INF("filter %d", err);

  err = can_add_rx_filter(can,
                          &rx_led,
                          "team",
                          &filter_team);
  LOG_INF("filter %d", err);

  // log controller state changes (error-passive, bus-off, ...) and dropped frames
  enum can_state last_state = CAN_STATE_ERROR_ACTIVE;
  while (true)
  {
    struct can_bus_err_cnt err_cnt;
    enum can_state state;
    err = can_get_state(can, &state, &err_cnt);
    if (err != 0)
    {
      LOG_ERR("failed to get CAN controller state: %d", err);
    }
    else if (state != last_state)
    {
      if (state == CAN_STATE_ERROR_ACTIVE)
      {
        LOG_INF("can state %s (tx err %d, rx err %d)", state_name(state),
                err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
      }
      else
      {
        LOG_WRN("can state %s (tx err %d, rx err %d)", state_name(state),
                err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
      }
      last_state = state;
    }

    atomic_val_t n = atomic_clear(&dropped);
    if (n > 0)
    {
      LOG_WRN("dropped %ld can frames", (long)n);
    }

    k_msleep(1000);
  }
}

K_THREAD_DEFINE(t_can,
                1024,
                &can_loop,
                0, 0, 0,
                5,
                0,
                1000);

ZBUS_CHAN_DEFINE(zbus_can,
                 struct zbus_can_msg,
                 NULL,
                 NULL,
                 ZBUS_OBSERVERS_EMPTY,
                 {});
