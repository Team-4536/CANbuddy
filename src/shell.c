#include <stdlib.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>

#include "zbus_can.h"

static int publish(const struct shell *sh, const struct zbus_can_msg *msg) {
  int err = zbus_chan_pub(&zbus_can, msg, K_NO_WAIT);
  if (err != 0) {
    shell_error(sh, "publish failed: %d", err);
  }
  return err;
}

static int cmd_pub_blue(const struct shell *sh, size_t argc, char **argv) {
  struct zbus_can_msg msg = {
    .source = CAN_SOURCE_RIO,
    .rio = {
        .redAlliance = 0
    }
  };
  return publish(sh, &msg);
}

static int cmd_pub_red(const struct shell *sh, size_t argc, char **argv) {
  struct zbus_can_msg msg = {
    .source = CAN_SOURCE_RIO,
    .rio = {
        .redAlliance = 1,
        .matchNumber = 511
    }
  };
  return publish(sh, &msg);
}

static int cmd_pub_manipulator(const struct shell *sh, size_t argc, char **argv) {
  if (argc < 3) {
    shell_error(sh, "missing args");
    return -EINVAL;
  }
  int elevator = atoi(argv[1]);
  int coral = atoi(argv[2]);
  struct zbus_can_msg msg = {
    .source = CAN_SOURCE_TEAM,
    .manipulator = {
        .elevatorPos = elevator,
        .coralState = coral
    }
  };
  return publish(sh, &msg);
}

static int cmd_enable(const struct shell *sh, size_t argc, char **argv) {
  static bool enabled = false;
  struct zbus_can_msg msg = {
    .source = CAN_SOURCE_RIO,
    .rio = {
        .enabled = enabled,
        .matchNumber = 511
    }
  };
  enabled = !enabled;
  return publish(sh, &msg);
}

SHELL_STATIC_SUBCMD_SET_CREATE(pub_subs,
  SHELL_CMD(b, NULL, "blue alliance.", cmd_pub_blue),
  SHELL_CMD(r, NULL, "red alliance.", cmd_pub_red),
  SHELL_CMD_ARG(m, NULL, "manipulator.", cmd_pub_manipulator, 3, 4),
  SHELL_CMD(e, NULL, "enable/disable", cmd_enable),
  SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(pub, &pub_subs, "publish to zbus_can commands", NULL);
